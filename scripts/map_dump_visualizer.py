#!/usr/bin/env python3
from __future__ import annotations

import io
import re
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

PROJECT_ROOT = Path(__file__).resolve().parents[1]
LOG_DIR = PROJECT_ROOT / "bluetooth_logs"


def parse_map_dump(path: Path) -> pd.DataFrame:
    raw_lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    cleaned_lines: list[str] = []

    i = 0
    while i < len(raw_lines):
        line = raw_lines[i].strip()
        if not line:
            i += 1
            continue
        if line.startswith("MAP_BEGIN") or line.startswith("MAP_END"):
            i += 1
            continue
        if line.startswith("index,"):
            cleaned_lines.append(line)
            i += 1
            continue

        merged = line
        while merged.count(",") < 7 and i + 1 < len(raw_lines):
            next_line = raw_lines[i + 1].strip()
            if not next_line or next_line.startswith("MAP_BEGIN") or next_line.startswith("MAP_END") or next_line.startswith("index,"):
                break
            if not any(ch.isdigit() for ch in next_line):
                break
            merged = f"{merged},{next_line}"
            i += 1

        parts = [part.strip() for part in merged.split(",")]
        if len(parts) == 8:
            cleaned_lines.append(",".join(parts))

        i += 1

    if not cleaned_lines:
        raise ValueError(f"No valid CSV rows found in {path}")

    frame = pd.read_csv(io.StringIO("\n".join(cleaned_lines)))
    required = ["distance_cm", "scan_angle_rad", "world_x", "world_y", "world_z"]
    missing = [column for column in required if column not in frame.columns]
    if missing:
        raise ValueError(f"Missing required columns in {path.name}: {missing}")

    frame = frame.copy()
    for column in required:
        frame[column] = pd.to_numeric(frame[column], errors="coerce")

    frame = frame.dropna(subset=required).reset_index(drop=True)
    return frame


def save_figure(fig: plt.Figure, out_path: Path) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    fig.tight_layout()
    fig.savefig(out_path, dpi=220, bbox_inches="tight")
    plt.close(fig)


def apply_controlled_run_transform(frame: pd.DataFrame) -> pd.DataFrame:
    """Apply the same control-run geometry transform used for the legacy graphing output.

    The transform does three things consistently for every capture:
    1. makes the first sample the origin,
    2. computes the relative x/y/z offsets from that origin,
    3. projects each lidar hit back into the robot-relative plane using the heading math.
    """
    out = frame.copy().sort_values("index").reset_index(drop=True)
    start_x = out["world_x"].iloc[0]
    start_y = out["world_y"].iloc[0]
    start_z = out["world_z"].iloc[0]

    out["distance_m"] = out["distance_cm"] / 100.0
    out["rel_x"] = out["world_x"] - start_x
    out["rel_y"] = out["world_y"] - start_y
    out["rel_z"] = out["world_z"] - start_z

    out["bearing_rad_from_origin"] = np.arctan2(out["rel_y"], out["rel_x"])
    out["estimated_heading_rad"] = out["bearing_rad_from_origin"] - out["scan_angle_rad"]
    out["obstacle_x_from_heading"] = out["distance_m"] * np.cos(out["estimated_heading_rad"] + out["scan_angle_rad"])
    out["obstacle_y_from_heading"] = out["distance_m"] * np.sin(out["estimated_heading_rad"] + out["scan_angle_rad"])
    out["obstacle_angle_rad"] = out["bearing_rad_from_origin"]
    return out


def plot_obstacle_map_2d(frame: pd.DataFrame, out_dir: Path) -> None:
    fig, ax = plt.subplots(figsize=(8, 8))
    sc = ax.scatter(
        frame["obstacle_x_from_heading"],
        frame["obstacle_y_from_heading"],
        c=frame["distance_cm"],
        cmap="plasma",
        s=35,
        alpha=0.9,
        edgecolors="k",
        linewidths=0.2,
    )
    ax.scatter(0, 0, color="black", s=70, zorder=3, label="start")
    ax.set_title("Obstacle map relative to start using angle + heading")
    ax.set_xlabel("x relative to start (m)")
    ax.set_ylabel("y relative to start (m)")
    ax.grid(True, linestyle="--", alpha=0.4)
    ax.axhline(0, color="gray", linewidth=1, alpha=0.5)
    ax.axvline(0, color="gray", linewidth=1, alpha=0.5)
    cbar = fig.colorbar(sc, ax=ax)
    cbar.set_label("Lidar distance (cm)")
    save_figure(fig, out_dir / "obstacle_map_2d.png")


def plot_obstacle_map_3d(frame: pd.DataFrame, out_dir: Path) -> None:
    fig = plt.figure(figsize=(9, 9))
    ax = fig.add_subplot(111, projection="3d")
    sc = ax.scatter(
        frame["rel_x"],
        frame["rel_y"],
        frame["rel_z"],
        c=frame["distance_cm"],
        cmap="viridis",
        s=22,
        alpha=0.9,
    )
    ax.set_title("Obstacle map relative to start with z included")
    ax.set_xlabel("x relative to start (m)")
    ax.set_ylabel("y relative to start (m)")
    ax.set_zlabel("z relative to start (m)")
    fig.colorbar(sc, ax=ax, pad=0.08, shrink=0.8).set_label("Lidar distance (cm)")
    save_figure(fig, out_dir / "obstacle_map_3d.png")


def plot_travel_map(frame: pd.DataFrame, out_dir: Path) -> None:
    travel = frame.copy()
    travel = travel.loc[travel["scan_angle_rad"].abs() < 0.1].copy()
    if travel.empty:
        travel = frame.copy()
    travel = travel.sort_values("index").reset_index(drop=True)
    travel["travel_x"] = travel["world_x"] - travel["world_x"].iloc[0]
    travel["travel_y"] = travel["world_y"] - travel["world_y"].iloc[0]

    path = pd.DataFrame({"x": [0.0], "y": [0.0]})
    path = pd.concat([path, travel[["travel_x", "travel_y"]].rename(columns={"travel_x": "x", "travel_y": "y"})], ignore_index=True)

    fig, ax = plt.subplots(figsize=(8, 8))
    ax.plot(path["x"], path["y"], color="#1f77b4", linewidth=2.5, marker="o", markersize=4)
    ax.scatter(0, 0, color="black", s=70, zorder=3)
    ax.set_title("Estimated robot travel map relative to start")
    ax.set_xlabel("x relative to start (m)")
    ax.set_ylabel("y relative to start (m)")
    ax.grid(True, linestyle="--", alpha=0.4)
    ax.axhline(0, color="gray", linewidth=1, alpha=0.5)
    ax.axvline(0, color="gray", linewidth=1, alpha=0.5)
    save_figure(fig, out_dir / "travel_map.png")


def plot_distance_histogram(frame: pd.DataFrame, out_dir: Path) -> None:
    fig, ax = plt.subplots(figsize=(8, 5))
    ax.hist(frame["distance_cm"], bins=25, color="#4c72b0", edgecolor="black", alpha=0.8)
    ax.set_title("Distance distribution")
    ax.set_xlabel("distance_cm")
    ax.set_ylabel("count")
    ax.grid(True, axis="y", linestyle="--", alpha=0.35)
    save_figure(fig, out_dir / "distance_histogram.png")


def summarize(frame: pd.DataFrame, path: Path, out_dir: Path) -> None:
    summary = [
        f"Source file: {path.name}",
        f"Total points: {len(frame)}",
        f"Distance range: {frame['distance_cm'].min():.2f} to {frame['distance_cm'].max():.2f} cm",
        f"X range: {frame['obstacle_x_from_heading'].min():.3f} to {frame['obstacle_x_from_heading'].max():.3f} m",
        f"Y range: {frame['obstacle_y_from_heading'].min():.3f} to {frame['obstacle_y_from_heading'].max():.3f} m",
        f"Z range: {frame['world_z'].min():.3f} to {frame['world_z'].max():.3f} m",
        f"Average distance: {frame['distance_cm'].mean():.2f} cm",
        f"Heading range: {frame['bearing_rad_from_origin'].min():.3f} to {frame['bearing_rad_from_origin'].max():.3f} rad",
    ]
    (out_dir / "summary.txt").write_text("\n".join(summary) + "\n", encoding="utf-8")


def process_file(path: Path) -> None:
    suffix = path.stem.split("_")[-1]
    location_name = f"mapped data _{suffix}"
    output_dir = LOG_DIR / location_name
    output_dir.mkdir(parents=True, exist_ok=True)

    for stale_name in ["topdown_depth_map.png", "z_depth_profile.png", "3d_point_cloud.png", "distance_vs_angle.png"]:
        stale_path = output_dir / stale_name
        if stale_path.exists():
            stale_path.unlink()

    frame = apply_controlled_run_transform(parse_map_dump(path))
    frame.to_csv(output_dir / "processed_points_relative.csv", index=False)

    summarize(frame, path, output_dir)
    plot_obstacle_map_2d(frame, output_dir)
    plot_obstacle_map_3d(frame, output_dir)
    plot_travel_map(frame, output_dir)
    plot_distance_histogram(frame, output_dir)


def main() -> None:
    LOG_DIR.mkdir(parents=True, exist_ok=True)
    files = sorted(LOG_DIR.glob("map_dump_*.csv"))
    if not files:
        raise FileNotFoundError(f"No map_dump_*.csv files found in {LOG_DIR}")

    for csv_path in files:
        process_file(csv_path)

    print(f"Generated map visualizations for {len(files)} files in {LOG_DIR}")


if __name__ == "__main__":
    main()
