#!/usr/bin/env python3
from __future__ import annotations

import io
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
from matplotlib.path import Path as MplPath
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

PROJECT_ROOT = Path(__file__).resolve().parents[1]
LOG_DIR = PROJECT_ROOT / "bluetooth_logs"
TRAVEL_ANGLE_RADIUS_RAD = 1.0
TRAVEL_KEEP_EVERY_N = 3
TRAVEL_ROLLING_WINDOW = 5
LIDAR_STEP_ANGLE_RAD = np.deg2rad(1.8)
STANDARD_GRAVITY_MS2 = 9.80665
INTEGRATION_ROLLING_WINDOW = 5
# The logged timestamps are in milliseconds, so the integration step must be in seconds.
OUTLIER_SIGMA = 1.0


def _repair_broken_data_row(parts: list[str], expected_fields: int) -> list[str]:
    repaired = [part.strip() for part in parts if part is not None and part.strip() != ""]
    while len(repaired) > expected_fields:
        merged = False
        for i in range(len(repaired) - 1):
            left = repaired[i]
            right = repaired[i + 1]
            if not left or not right:
                continue
            candidate = f"{left}{right}"
            try:
                float(candidate)
            except ValueError:
                continue

            repaired[i] = candidate
            del repaired[i + 1]
            merged = True
            break

        if not merged:
            break

    return repaired[:expected_fields]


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

        parts = [part.strip() for part in line.split(",") if part.strip() != ""]
        expected_fields = 9
        while len(parts) < expected_fields and i + 1 < len(raw_lines):
            next_line = raw_lines[i + 1].strip()
            if not next_line or next_line.startswith("MAP_BEGIN") or next_line.startswith("MAP_END") or next_line.startswith("index,"):
                break
            if not any(ch.isdigit() for ch in next_line):
                break
            parts.extend(part.strip() for part in next_line.split(",") if part.strip() != "")
            i += 1

        if len(parts) > expected_fields:
            parts = _repair_broken_data_row(parts, expected_fields)

        if len(parts) >= expected_fields:
            cleaned_lines.append(",".join(parts[:expected_fields]))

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
    if "stop_point" in frame.columns:
        frame["stop_point"] = pd.to_numeric(frame["stop_point"], errors="coerce").fillna(0).astype(bool)

    frame = frame.dropna(subset=required).reset_index(drop=True)
    return frame


def save_figure(fig: plt.Figure, out_path: Path) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    fig.tight_layout()
    fig.savefig(out_path, dpi=220, bbox_inches="tight")
    plt.close(fig)


def set_equal_xy_scale(ax: plt.Axes, x_values: pd.Series, y_values: pd.Series, pad_ratio: float = 0.08, min_span: float = 1.0) -> None:
    x = pd.to_numeric(x_values, errors="coerce").to_numpy(dtype=float)
    y = pd.to_numeric(y_values, errors="coerce").to_numpy(dtype=float)

    x = x[np.isfinite(x)]
    y = y[np.isfinite(y)]

    if x.size == 0 or y.size == 0:
        ax.set_aspect("equal", adjustable="box")
        return

    x_min = min(float(np.min(x)), 0.0)
    x_max = max(float(np.max(x)), 0.0)
    y_min = min(float(np.min(y)), 0.0)
    y_max = max(float(np.max(y)), 0.0)

    x_center = (x_min + x_max) * 0.5
    y_center = (y_min + y_max) * 0.5

    span = max(x_max - x_min, y_max - y_min, min_span)
    half = (span * (1.0 + pad_ratio)) * 0.5

    ax.set_xlim(x_center - half, x_center + half)
    ax.set_ylim(y_center - half, y_center + half)
    ax.set_aspect("equal", adjustable="box")


def _normalize_travel_xy(travel: pd.DataFrame) -> pd.DataFrame:
    travel = travel.sort_values("index").reset_index(drop=True)
    travel["travel_x"] = travel["world_x"] - travel["world_x"].iloc[0]
    travel["travel_y"] = travel["world_y"] - travel["world_y"].iloc[0]

    path = pd.DataFrame({"x": [0.0], "y": [0.0]})
    return pd.concat(
        [path, travel[["travel_x", "travel_y"]].rename(columns={"travel_x": "x", "travel_y": "y"})],
        ignore_index=True,
    )


def mean_rows_in_blocks(frame: pd.DataFrame, block_size: int, columns: list[str]) -> pd.DataFrame:
    size = max(1, int(block_size))
    if frame.empty:
        return frame.copy()

    work = frame.reset_index(drop=True).copy()
    work["block_id"] = np.arange(len(work)) // size

    meaned = work.groupby("block_id", as_index=False)[columns].mean()
    meaned["index"] = np.arange(len(meaned), dtype=float)
    return meaned


def fill_gaps_with_neighbor_averages(values: np.ndarray) -> np.ndarray:
    out = values.copy().astype(float)
    n = len(out)
    i = 0
    while i < n:
        if np.isfinite(out[i]):
            i += 1
            continue

        start = i
        while i < n and not np.isfinite(out[i]):
            i += 1
        end = i - 1

        left = start - 1
        right = i if i < n else -1
        left_ok = left >= 0 and np.isfinite(out[left])
        right_ok = right >= 0 and right < n and np.isfinite(out[right])

        if left_ok and right_ok:
            span = right - left
            for k in range(start, end + 1):
                alpha = (k - left) / span
                out[k] = ((1.0 - alpha) * out[left]) + (alpha * out[right])
        elif left_ok:
            out[start : end + 1] = out[left]
        elif right_ok:
            out[start : end + 1] = out[right]
        else:
            out[start : end + 1] = 0.0

    return out


def filter_inliers_95_and_fill(values: np.ndarray, sigma: float = OUTLIER_SIGMA) -> tuple[np.ndarray, np.ndarray, float, float]:
    arr = values.copy().astype(float)
    finite = np.isfinite(arr)
    if not np.any(finite):
        zeros = np.zeros_like(arr, dtype=float)
        inliers = np.zeros_like(arr, dtype=bool)
        return zeros, inliers, 0.0, 0.0

    abs_arr = np.abs(arr[finite])
    mean = float(np.nanmean(abs_arr))
    std = float(np.nanstd(abs_arr))
    if std <= 1e-12:
        inliers = finite.copy()
    else:
        inliers = finite & (np.abs(np.abs(arr) - mean) <= (sigma * std))

    filtered = arr.copy()
    filtered[~inliers] = np.nan
    filtered = fill_gaps_with_neighbor_averages(filtered)
    return filtered, inliers, mean, std


def apply_initial_calibration_offset(values: np.ndarray, stop_mask: np.ndarray, window_size: int = 8) -> tuple[np.ndarray, float]:
    arr = values.copy().astype(float)
    baseline_idx = np.where(stop_mask)[0]
    if baseline_idx.size == 0:
        baseline_idx = np.arange(min(window_size, len(arr)))

    baseline_idx = baseline_idx[: min(len(baseline_idx), window_size)]
    baseline_idx = baseline_idx[np.isfinite(arr[baseline_idx])]
    if baseline_idx.size == 0:
        return arr, 0.0

    offset = float(np.nanmean(arr[baseline_idx]))
    arr = arr - offset
    return arr, offset


def build_world_sampled_path(frame: pd.DataFrame, step: int) -> pd.DataFrame:
    stride = max(1, int(step))
    source = frame.sort_values("index").copy()

    x_col = "world_x"
    y_col = "world_y"
    if {"pose_x_est", "pose_y_est"}.issubset(source.columns):
        x_col = "pose_x_est"
        y_col = "pose_y_est"

    sampled = mean_rows_in_blocks(source, stride, [x_col, y_col])
    if sampled.empty:
        sampled = frame.iloc[[0]].copy()

    sampled["travel_x"] = sampled[x_col] - sampled[x_col].iloc[0]
    sampled["travel_y"] = sampled[y_col] - sampled[y_col].iloc[0]

    return pd.DataFrame({"x": sampled["travel_x"], "y": sampled["travel_y"]})


def build_position_travel_path(frame: pd.DataFrame) -> pd.DataFrame:
    source = frame.sort_values("index").reset_index(drop=True)
    if {"pose_x_est", "pose_y_est"}.issubset(source.columns):
        x = source["pose_x_est"].to_numpy(dtype=float)
        y = source["pose_y_est"].to_numpy(dtype=float)
    else:
        x = source["world_x"].to_numpy(dtype=float)
        y = source["world_y"].to_numpy(dtype=float)

    if x.size == 0 or y.size == 0:
        return pd.DataFrame({"x": [0.0], "y": [0.0]})

    x = x - x[0]
    y = y - y[0]
    return pd.DataFrame({"x": x, "y": y})


def estimate_pose_from_logged_data(frame: pd.DataFrame, smoothing_window: int = 1) -> pd.DataFrame:
    """Estimate pose using recursive vector integration of acceleration with heading and dt.

    Per interval i->i+1:
      v[i+1] = v[i] + a_world[i] * dt[i]
      p[i+1] = p[i] + ((v[i] + v[i+1]) / 2) * dt[i]
    """
    out = frame.copy().sort_values("index").reset_index(drop=True)
    if out.empty:
        return out

    heading_raw = np.unwrap(out["scan_angle_rad"].to_numpy(dtype=float))
    heading = pd.Series(heading_raw).rolling(window=INTEGRATION_ROLLING_WINDOW, min_periods=1).mean().to_numpy(dtype=float)
    out["heading_est_rad"] = heading

    stop_mask = np.zeros(len(out), dtype=bool)
    if "stop_point" in out.columns:
        stop_mask = pd.to_numeric(out["stop_point"], errors="coerce").fillna(0).astype(bool).to_numpy(dtype=bool)

    # Recover IMU accel-like body-frame values (g) from currently logged fields.
    accel_x_g_raw = out["world_x"].to_numpy(dtype=float) - out["distance_m"].to_numpy(dtype=float) * np.cos(heading_raw)
    accel_y_g_raw = out["world_y"].to_numpy(dtype=float) - out["distance_m"].to_numpy(dtype=float) * np.sin(heading_raw)

    accel_x_g_raw, _ = apply_initial_calibration_offset(accel_x_g_raw, stop_mask)
    accel_y_g_raw, _ = apply_initial_calibration_offset(accel_y_g_raw, stop_mask)

    accel_x_g_raw[stop_mask] = 0.0
    accel_y_g_raw[stop_mask] = 0.0

    accel_x_g = pd.Series(accel_x_g_raw).rolling(window=INTEGRATION_ROLLING_WINDOW, min_periods=1).mean().to_numpy(dtype=float)
    accel_y_g = pd.Series(accel_y_g_raw).rolling(window=INTEGRATION_ROLLING_WINDOW, min_periods=1).mean().to_numpy(dtype=float)

    accel_x_ms2_body = accel_x_g * STANDARD_GRAVITY_MS2
    accel_y_ms2_body = accel_y_g * STANDARD_GRAVITY_MS2

    # Rotate body acceleration vectors into world frame using heading.
    accel_x_ms2_world_raw = (accel_x_ms2_body * np.cos(heading)) - (accel_y_ms2_body * np.sin(heading))
    accel_y_ms2_world_raw = (accel_x_ms2_body * np.sin(heading)) + (accel_y_ms2_body * np.cos(heading))
    accel_x_ms2_world_raw, _ = apply_initial_calibration_offset(accel_x_ms2_world_raw, stop_mask)
    accel_y_ms2_world_raw, _ = apply_initial_calibration_offset(accel_y_ms2_world_raw, stop_mask)
    accel_x_ms2_world_raw[stop_mask] = 0.0
    accel_y_ms2_world_raw[stop_mask] = 0.0

    accel_x_ms2_world, accel_x_inlier, accel_x_mean_raw, accel_x_std_raw = filter_inliers_95_and_fill(accel_x_ms2_world_raw)
    accel_y_ms2_world, accel_y_inlier, accel_y_mean_raw, accel_y_std_raw = filter_inliers_95_and_fill(accel_y_ms2_world_raw)

    ts_ms = pd.to_numeric(out["timestamp_ms"], errors="coerce").to_numpy(dtype=float)
    ts_ms = np.nan_to_num(ts_ms, nan=0.0)
    # timestamp_ms is in milliseconds, so convert to seconds before integrating acceleration.
    dt = np.diff(ts_ms, prepend=ts_ms[0]) / 1000.0
    dt[0] = 0.0
    dt = np.clip(dt, 0.0, 2.0)

    n = len(out)
    vel_x = np.zeros(n, dtype=float)
    vel_y = np.zeros(n, dtype=float)
    pos_x = np.zeros(n, dtype=float)
    pos_y = np.zeros(n, dtype=float)

    # Each velocity sample is derived from the corresponding acceleration sample and its dt.
    # Do not accumulate the previous velocity; this preserves the single-step estimate.
    for i in range(1, n):
        if stop_mask[i]:
            vel_x[i] = 0.0
            vel_y[i] = 0.0
        else:
            vel_x[i] = accel_x_ms2_world[i] * dt[i]
            vel_y[i] = accel_y_ms2_world[i] * dt[i]

        v_avg_x = 0.5 * (vel_x[i - 1] + vel_x[i])
        v_avg_y = 0.5 * (vel_y[i - 1] + vel_y[i])

        pos_x[i] = pos_x[i - 1] + (v_avg_x * dt[i])
        pos_y[i] = pos_y[i - 1] + (v_avg_y * dt[i])

    vel_x_raw = vel_x.copy()
    vel_y_raw = vel_y.copy()
    vel_x, vel_x_inlier, vel_x_mean_raw, vel_x_std_raw = filter_inliers_95_and_fill(vel_x_raw)
    vel_y, vel_y_inlier, vel_y_mean_raw, vel_y_std_raw = filter_inliers_95_and_fill(vel_y_raw)

    pos_x_raw = np.zeros(n, dtype=float)
    pos_y_raw = np.zeros(n, dtype=float)
    for i in range(n - 1):
        dt_i = dt[i + 1]
        v_avg_x = 0.5 * (vel_x[i] + vel_x[i + 1])
        v_avg_y = 0.5 * (vel_y[i] + vel_y[i + 1])
        pos_x_raw[i + 1] = pos_x_raw[i] + (v_avg_x * dt_i)
        pos_y_raw[i + 1] = pos_y_raw[i] + (v_avg_y * dt_i)

    pos_x, pos_x_inlier, pos_x_mean_raw, pos_x_std_raw = filter_inliers_95_and_fill(pos_x_raw)
    pos_y, pos_y_inlier, pos_y_mean_raw, pos_y_std_raw = filter_inliers_95_and_fill(pos_y_raw)

    if smoothing_window > 1 and n >= smoothing_window:
        pos_x = pd.Series(pos_x).rolling(window=smoothing_window, min_periods=1).mean().to_numpy(dtype=float)
        pos_y = pd.Series(pos_y).rolling(window=smoothing_window, min_periods=1).mean().to_numpy(dtype=float)

    out["dt_s"] = dt
    out["accel_x_est_g"] = accel_x_g
    out["accel_y_est_g"] = accel_y_g
    out["accel_x_world_ms2_raw"] = accel_x_ms2_world_raw
    out["accel_y_world_ms2_raw"] = accel_y_ms2_world_raw
    out["accel_x_world_ms2"] = accel_x_ms2_world
    out["accel_y_world_ms2"] = accel_y_ms2_world
    out["accel_inlier"] = accel_x_inlier & accel_y_inlier
    out["accel_x_mean_raw"] = accel_x_mean_raw
    out["accel_x_std_raw"] = accel_x_std_raw
    out["accel_y_mean_raw"] = accel_y_mean_raw
    out["accel_y_std_raw"] = accel_y_std_raw
    out["vel_x_est_mps_raw"] = vel_x_raw
    out["vel_y_est_mps_raw"] = vel_y_raw
    out["vel_x_est_mps"] = vel_x
    out["vel_y_est_mps"] = vel_y
    out["velocity_inlier"] = vel_x_inlier & vel_y_inlier
    out["vel_x_mean_raw"] = vel_x_mean_raw
    out["vel_x_std_raw"] = vel_x_std_raw
    out["vel_y_mean_raw"] = vel_y_mean_raw
    out["vel_y_std_raw"] = vel_y_std_raw
    out["speed_est_mps"] = np.sqrt((vel_x * vel_x) + (vel_y * vel_y))
    out["pose_x_est_raw"] = pos_x_raw
    out["pose_y_est_raw"] = pos_y_raw
    out["pose_x_est"] = pos_x - pos_x[0]
    out["pose_y_est"] = pos_y - pos_y[0]
    out["position_inlier"] = pos_x_inlier & pos_y_inlier
    out["pos_x_mean_raw"] = pos_x_mean_raw
    out["pos_x_std_raw"] = pos_x_std_raw
    out["pos_y_mean_raw"] = pos_y_mean_raw
    out["pos_y_std_raw"] = pos_y_std_raw
    return out


def _best_pose_reference(frame: pd.DataFrame) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Return the strongest available pose reference for obstacle reprojection.

    Prefer the estimated pose when it is finite, then fall back to the logged world position,
    and finally default to the origin only for empty data. This keeps obstacle placement based
    on the most defensible robot state while preserving the existing pipeline.
    """
    out = frame.copy()

    if {"pose_x_est", "pose_y_est"}.issubset(out.columns):
        pose_x = pd.to_numeric(out["pose_x_est"], errors="coerce").to_numpy(dtype=float)
        pose_y = pd.to_numeric(out["pose_y_est"], errors="coerce").to_numpy(dtype=float)
        valid = np.isfinite(pose_x) & np.isfinite(pose_y)
        if valid.any():
            return pose_x, pose_y, valid

    if {"world_x", "world_y"}.issubset(out.columns):
        pose_x = pd.to_numeric(out["world_x"], errors="coerce").to_numpy(dtype=float)
        pose_y = pd.to_numeric(out["world_y"], errors="coerce").to_numpy(dtype=float)
        valid = np.isfinite(pose_x) & np.isfinite(pose_y)
        if valid.any():
            return pose_x, pose_y, valid

    pose_x = np.zeros(len(out), dtype=float)
    pose_y = np.zeros(len(out), dtype=float)
    return pose_x, pose_y, np.zeros(len(out), dtype=bool)


def reproject_obstacles_from_estimated_pose(frame: pd.DataFrame, step_angle_rad: float = LIDAR_STEP_ANGLE_RAD) -> pd.DataFrame:
    """Recompute obstacle XY from the strongest available pose + heading + lidar distance (+ step when available)."""
    out = frame.copy().sort_values("index").reset_index(drop=True)

    pose_x, pose_y, _ = _best_pose_reference(out)
    if {"heading_est_rad"}.issubset(out.columns):
        heading = pd.to_numeric(out["heading_est_rad"], errors="coerce").to_numpy(dtype=float)
    else:
        heading = pd.to_numeric(out["scan_angle_rad"], errors="coerce").to_numpy(dtype=float)
    heading = np.nan_to_num(heading, nan=0.0)

    if "lidar_step" in out.columns and out["lidar_step"].nunique() > 1:
        step_offset = (out["lidar_step"].to_numpy(dtype=float) - out["lidar_step"].iloc[0]) * step_angle_rad
    else:
        step_offset = np.zeros(len(out), dtype=float)

    beam_angle = heading + step_offset
    distance_m = pd.to_numeric(out["distance_m"], errors="coerce").to_numpy(dtype=float)
    distance_m = np.nan_to_num(distance_m, nan=0.0)

    out["pose_x_used_for_reprojection"] = pose_x
    out["pose_y_used_for_reprojection"] = pose_y
    out["obstacle_x_from_heading"] = pose_x + distance_m * np.cos(beam_angle)
    out["obstacle_y_from_heading"] = pose_y + distance_m * np.sin(beam_angle)
    out["obstacle_angle_rad"] = beam_angle
    return out


def build_travel_path_current(frame: pd.DataFrame) -> pd.DataFrame:
    """Current shortcut method: wider-angle filter + mean of every N-row block."""
    travel = frame.copy()
    travel = travel.loc[travel["scan_angle_rad"].abs() < TRAVEL_ANGLE_RADIUS_RAD].copy()
    if travel.empty:
        travel = frame.copy()

    step = max(1, TRAVEL_KEEP_EVERY_N)
    x_col = "world_x"
    y_col = "world_y"
    if {"pose_x_est", "pose_y_est"}.issubset(travel.columns):
        x_col = "pose_x_est"
        y_col = "pose_y_est"

    travel = mean_rows_in_blocks(travel.sort_values("index"), step, [x_col, y_col, "index"])
    if x_col != "world_x" or y_col != "world_y":
        travel = travel.rename(columns={x_col: "world_x", y_col: "world_y"})
    if travel.empty:
        travel = frame.iloc[[0]].copy()

    return _normalize_travel_xy(travel)


def build_travel_path_reconstructed(frame: pd.DataFrame, rolling_window: int = TRAVEL_ROLLING_WINDOW) -> pd.DataFrame:
    """Sequential pose-integration method from all rows.

    1) Reconstruct robot pose per row from obstacle world point + ray angle.
    2) Compute successive deltas.
    3) Accumulate deltas from origin.
    4) Optionally smooth with rolling mean.
    """
    if frame.empty:
        return pd.DataFrame({"x": [0.0], "y": [0.0]})

    if {"pose_x_est", "pose_y_est"}.issubset(frame.columns):
        robot_x = frame["pose_x_est"]
        robot_y = frame["pose_y_est"]
    else:
        robot_x = frame["world_x"] - (frame["distance_m"] * np.cos(frame["scan_angle_rad"]))
        robot_y = frame["world_y"] - (frame["distance_m"] * np.sin(frame["scan_angle_rad"]))

    base = pd.DataFrame({"x": robot_x.to_numpy(dtype=float), "y": robot_y.to_numpy(dtype=float)})
    base = base.replace([np.inf, -np.inf], np.nan).dropna().reset_index(drop=True)
    if base.empty:
        return pd.DataFrame({"x": [0.0], "y": [0.0]})

    base["dx"] = base["x"].diff().fillna(0.0)
    base["dy"] = base["y"].diff().fillna(0.0)

    path = pd.DataFrame()
    path["x"] = base["dx"].cumsum()
    path["y"] = base["dy"].cumsum()

    if rolling_window > 1 and len(path) >= rolling_window:
        path["x"] = path["x"].rolling(window=rolling_window, min_periods=1).mean()
        path["y"] = path["y"].rolling(window=rolling_window, min_periods=1).mean()

    path["x"] = path["x"] - path["x"].iloc[0]
    path["y"] = path["y"] - path["y"].iloc[0]

    origin = pd.DataFrame({"x": [0.0], "y": [0.0]})
    return pd.concat([origin, path], ignore_index=True)


def save_reconstructed_travel_csv(path: pd.DataFrame, out_path: Path) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    path.to_csv(out_path, index_label="index")


def binary_dilate(mask: np.ndarray) -> np.ndarray:
    padded = np.pad(mask.astype(np.uint8), 1, mode="constant", constant_values=0)
    out = np.zeros_like(mask, dtype=np.uint8)
    for dy in range(3):
        for dx in range(3):
            out = np.maximum(out, padded[dy : dy + mask.shape[0], dx : dx + mask.shape[1]])
    return out


def binary_erode(mask: np.ndarray) -> np.ndarray:
    padded = np.pad(mask.astype(np.uint8), 1, mode="constant", constant_values=0)
    out = np.ones_like(mask, dtype=np.uint8)
    for dy in range(3):
        for dx in range(3):
            out = np.minimum(out, padded[dy : dy + mask.shape[0], dx : dx + mask.shape[1]])
    return out


def morphological_close(mask: np.ndarray, iterations: int = 1) -> np.ndarray:
    closed = mask.astype(np.uint8)
    for _ in range(iterations):
        closed = binary_dilate(closed)
    for _ in range(iterations):
        closed = binary_erode(closed)
    return closed


def build_occupancy_grid(frame: pd.DataFrame, cell_size_m: float = 0.08, margin_m: float = 0.15) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    x = frame["obstacle_x_from_heading"].to_numpy(dtype=float)
    y = frame["obstacle_y_from_heading"].to_numpy(dtype=float)

    x_min = min(float(np.min(x)), 0.0) - margin_m
    x_max = max(float(np.max(x)), 0.0) + margin_m
    y_min = min(float(np.min(y)), 0.0) - margin_m
    y_max = max(float(np.max(y)), 0.0) + margin_m

    nx = max(8, int(np.ceil((x_max - x_min) / cell_size_m)))
    ny = max(8, int(np.ceil((y_max - y_min) / cell_size_m)))

    x_edges = x_min + np.arange(nx + 1) * cell_size_m
    y_edges = y_min + np.arange(ny + 1) * cell_size_m

    grid = np.zeros((ny, nx), dtype=np.uint8)

    ix = np.floor((x - x_min) / cell_size_m).astype(int)
    iy = np.floor((y - y_min) / cell_size_m).astype(int)

    valid = (ix >= 0) & (ix < nx) & (iy >= 0) & (iy < ny)
    grid[iy[valid], ix[valid]] = 1

    x_centers = (x_edges[:-1] + x_edges[1:]) * 0.5
    y_centers = (y_edges[:-1] + y_edges[1:]) * 0.5
    return grid, x_centers, y_centers


def extract_boundary_polylines(frame: pd.DataFrame, cell_size_m: float = 0.08, close_iterations: int = 2) -> list[np.ndarray]:
    grid, x_centers, y_centers = build_occupancy_grid(frame, cell_size_m=cell_size_m)
    grid_closed = morphological_close(grid, iterations=close_iterations)

    xx, yy = np.meshgrid(x_centers, y_centers)
    fig, ax = plt.subplots(figsize=(6, 6))
    contour = ax.contour(xx, yy, grid_closed.astype(float), levels=[0.5], linewidths=1.5)

    polylines: list[np.ndarray] = []
    for level_segments in contour.allsegs:
        for segment in level_segments:
            if segment.shape[0] >= 3:
                polylines.append(segment.copy())

    plt.close(fig)
    return polylines


def exclude_polylines_containing_travel_points(polylines: list[np.ndarray], travel_path: pd.DataFrame) -> list[np.ndarray]:
    """Remove boundary polylines that enclose any known traveled point."""
    if not polylines or travel_path.empty:
        return polylines

    travel_xy = travel_path[["x", "y"]].to_numpy(dtype=float)
    if travel_xy.size == 0:
        return polylines

    kept: list[np.ndarray] = []
    for poly in polylines:
        if poly.shape[0] < 3:
            continue

        polygon = MplPath(poly, closed=True)
        contains_any_travel = bool(np.any(polygon.contains_points(travel_xy, radius=1e-9)))
        if not contains_any_travel:
            kept.append(poly)

    return kept


def save_boundary_polylines_csv(polylines: list[np.ndarray], out_path: Path) -> None:
    rows: list[tuple[int, int, float, float]] = []
    for contour_id, poly in enumerate(polylines):
        for point_index, (x, y) in enumerate(poly):
            rows.append((contour_id, point_index, float(x), float(y)))

    out_path.parent.mkdir(parents=True, exist_ok=True)
    if rows:
        df = pd.DataFrame(rows, columns=["contour_id", "point_index", "x_m", "y_m"])
    else:
        df = pd.DataFrame(columns=["contour_id", "point_index", "x_m", "y_m"])
    df.to_csv(out_path, index=False)


def filter_boundary_points_near_path(frame: pd.DataFrame, path: pd.DataFrame, radius_m: float = 0.10) -> pd.DataFrame:
    if frame.empty or path.empty:
        return frame.copy()

    obstacle_xy = frame[["obstacle_x_from_heading", "obstacle_y_from_heading"]].to_numpy(dtype=float)
    path_xy = path[["x", "y"]].to_numpy(dtype=float)

    if obstacle_xy.size == 0 or path_xy.size == 0:
        return frame.copy()

    # Keep only points farther than radius_m from every traveled sample.
    diff = obstacle_xy[:, None, :] - path_xy[None, :, :]
    dist2 = np.sum(diff * diff, axis=2)
    min_dist2 = np.min(dist2, axis=1)
    keep_mask = min_dist2 > (radius_m * radius_m)

    filtered = frame.loc[keep_mask].copy().reset_index(drop=True)
    if filtered.empty:
        # Avoid generating empty maps when all points are inside the exclusion radius.
        return frame.copy()
    return filtered


def plot_boundary_graph(ax: plt.Axes,
                        boundary_frame: pd.DataFrame,
                        polylines: list[np.ndarray],
                        title: str,
                        travel_path: pd.DataFrame | None = None,
                        points_label: str = "boundary candidates") -> None:
    ax.scatter(
        boundary_frame["obstacle_x_from_heading"],
        boundary_frame["obstacle_y_from_heading"],
        s=10,
        c="#999999",
        alpha=0.35,
        label=points_label,
    )

    for i, poly in enumerate(polylines):
        ax.plot(poly[:, 0], poly[:, 1], color="#d62728", linewidth=2.0, alpha=0.95, label="boundary" if i == 0 else None)

    if travel_path is not None:
        ax.plot(
            travel_path["x"],
            travel_path["y"],
            color="#1f77b4",
            linewidth=2.2,
            marker="o",
            markersize=3,
            alpha=0.9,
            label="travel path",
        )

    ax.scatter(0, 0, color="black", s=70, zorder=3, label="start")
    ax.set_title(title)
    ax.set_xlabel("x relative to start (m)")
    ax.set_ylabel("y relative to start (m)")
    ax.grid(True, linestyle="--", alpha=0.4)
    ax.axhline(0, color="gray", linewidth=1, alpha=0.5)
    ax.axvline(0, color="gray", linewidth=1, alpha=0.5)
    set_equal_xy_scale(ax, boundary_frame["obstacle_x_from_heading"], boundary_frame["obstacle_y_from_heading"])
    ax.legend(loc="best")


def plot_boundary_map_lines(frame: pd.DataFrame, out_dir: Path, position_path: pd.DataFrame) -> None:
    path = position_path

    raw_polylines = extract_boundary_polylines(frame)
    raw_polylines = exclude_polylines_containing_travel_points(raw_polylines, path)
    save_boundary_polylines_csv(raw_polylines, out_dir / "boundary_polylines_raw.csv")

    fig_raw, ax_raw = plt.subplots(figsize=(8, 8))
    plot_boundary_graph(
        ax_raw,
        frame,
        raw_polylines,
        title="Boundary map (before travel overlay / filtering)",
        travel_path=None,
        points_label="obstacle points",
    )
    save_figure(fig_raw, out_dir / "boundary_map_before_analysis.png")

    fig_overlay, ax_overlay = plt.subplots(figsize=(8, 8))
    plot_boundary_graph(
        ax_overlay,
        frame,
        raw_polylines,
        title="Boundary map with position travel overlay",
        travel_path=path,
        points_label="obstacle points",
    )
    save_figure(fig_overlay, out_dir / "boundary_map_with_travel_overlay.png")

    boundary_frame = filter_boundary_points_near_path(frame, path, radius_m=0.10)
    filtered_polylines = extract_boundary_polylines(boundary_frame)
    filtered_polylines = exclude_polylines_containing_travel_points(filtered_polylines, path)
    save_boundary_polylines_csv(filtered_polylines, out_dir / "boundary_polylines_filtered.csv")
    save_boundary_polylines_csv(filtered_polylines, out_dir / "boundary_polylines.csv")

    fig_filtered, ax_filtered = plt.subplots(figsize=(8, 8))
    plot_boundary_graph(
        ax_filtered,
        boundary_frame,
        filtered_polylines,
        title="Boundary map with position travel overlay (10 cm exclusion)",
        travel_path=path,
        points_label="boundary candidates (after 10cm exclusion)",
    )
    filtered_primary_path = out_dir / "boundary_map_with_overlay_filtered_10cm.png"
    save_figure(fig_filtered, filtered_primary_path)
    (out_dir / "boundary_map_lines.png").write_bytes(filtered_primary_path.read_bytes())


def build_travel_paths(frame: pd.DataFrame) -> tuple[pd.DataFrame, pd.DataFrame]:
    current_path = build_travel_path_current(frame)
    reconstructed_path = build_travel_path_reconstructed(frame)
    return current_path, reconstructed_path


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
    set_equal_xy_scale(ax, frame["obstacle_x_from_heading"], frame["obstacle_y_from_heading"])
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


def plot_position_travel_map(path: pd.DataFrame, out_dir: Path) -> None:
    fig, ax = plt.subplots(figsize=(8, 8))
    ax.plot(path["x"], path["y"], color="#1f77b4", linewidth=2.5, marker="o", markersize=4)
    ax.scatter(0, 0, color="black", s=70, zorder=3)
    ax.set_title("Estimated robot position travel map relative to start")
    ax.set_xlabel("x relative to start (m)")
    ax.set_ylabel("y relative to start (m)")
    ax.grid(True, linestyle="--", alpha=0.4)
    ax.axhline(0, color="gray", linewidth=1, alpha=0.5)
    ax.axvline(0, color="gray", linewidth=1, alpha=0.5)
    set_equal_xy_scale(ax, path["x"], path["y"])
    save_figure(fig, out_dir / "position_travel_map.png")


def plot_velocity_graph(frame: pd.DataFrame, out_dir: Path) -> None:
    if not {"vel_x_est_mps", "vel_y_est_mps", "speed_est_mps"}.issubset(frame.columns):
        return

    x_axis = frame["timestamp_ms"] if "timestamp_ms" in frame.columns else frame.index
    x_label = "timestamp_ms" if "timestamp_ms" in frame.columns else "sample index"

    fig, ax = plt.subplots(figsize=(10, 5))
    ax.plot(x_axis, frame["vel_x_est_mps"], color="#1f77b4", linewidth=1.8, label="vx (m/s)")
    ax.plot(x_axis, frame["vel_y_est_mps"], color="#ff7f0e", linewidth=1.8, label="vy (m/s)")
    ax.plot(x_axis, frame["speed_est_mps"], color="#2ca02c", linewidth=2.1, label="speed (m/s)")
    ax.set_title("Estimated velocity over time")
    ax.set_xlabel(x_label)
    ax.set_ylabel("m/s")
    ax.grid(True, linestyle="--", alpha=0.35)
    ax.legend(loc="best")
    save_figure(fig, out_dir / "velocity_graph.png")


def plot_travel_map_world_sampled(frame: pd.DataFrame, out_dir: Path, step: int, label: str, file_suffix: str) -> pd.DataFrame:
    world_path = build_world_sampled_path(frame, step)
    world_path.to_csv(out_dir / f"travel_world_xy_{file_suffix}.csv", index_label="index")

    fig, ax = plt.subplots(figsize=(8, 8))
    ax.plot(
        world_path["x"],
        world_path["y"],
        color="#2ca02c",
        linewidth=2.2,
        marker="o",
        markersize=4,
        alpha=0.9,
        label=label,
    )
    ax.scatter(0, 0, color="black", s=70, zorder=3, label="start")
    ax.set_title("Travel map (mean-sampled estimated pose path)")
    ax.set_xlabel("x relative to start (m)")
    ax.set_ylabel("y relative to start (m)")
    ax.grid(True, linestyle="--", alpha=0.4)
    ax.axhline(0, color="gray", linewidth=1, alpha=0.5)
    ax.axvline(0, color="gray", linewidth=1, alpha=0.5)
    set_equal_xy_scale(ax, world_path["x"], world_path["y"])
    ax.legend(loc="best")

    save_figure(fig, out_dir / f"travel_map_world_xy_{file_suffix}.png")
    return world_path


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
        f"Mean distance: {frame['distance_cm'].mean():.2f} cm",
        f"Heading range: {frame['bearing_rad_from_origin'].min():.3f} to {frame['bearing_rad_from_origin'].max():.3f} rad",
    ]
    (out_dir / "summary.txt").write_text("\n".join(summary) + "\n", encoding="utf-8")


def save_velocity_artifacts(frame: pd.DataFrame, out_dir: Path) -> None:
    cols = [
        "index",
        "timestamp_ms",
        "dt_s",
        "heading_est_rad",
        "accel_x_est_g",
        "accel_y_est_g",
        "accel_x_world_ms2",
        "accel_y_world_ms2",
        "vel_x_est_mps",
        "vel_y_est_mps",
        "speed_est_mps",
        "pose_x_est",
        "pose_y_est",
    ]
    available = [c for c in cols if c in frame.columns]
    velocity_df = frame[available].copy()
    velocity_df.to_csv(out_dir / "velocity_profile.csv", index=False)

    if "speed_est_mps" in frame.columns:
        speed = pd.to_numeric(frame["speed_est_mps"], errors="coerce").fillna(0.0)
        summary = [
            f"Samples: {len(frame)}",
            f"Mean speed: {speed.mean():.4f} m/s",
            f"Median speed: {speed.median():.4f} m/s",
            f"Max speed: {speed.max():.4f} m/s",
            f"Final speed: {speed.iloc[-1]:.4f} m/s",
            f"Total dt: {pd.to_numeric(frame.get('dt_s', pd.Series(dtype=float)), errors='coerce').fillna(0.0).sum():.3f} s",
        ]
        (out_dir / "velocity_summary.txt").write_text("\n".join(summary) + "\n", encoding="utf-8")


def save_position_artifacts(frame: pd.DataFrame, path: pd.DataFrame, out_dir: Path) -> None:
    cols = [
        "index",
        "timestamp_ms",
        "heading_est_rad",
        "pose_x_est",
        "pose_y_est",
    ]
    available = [c for c in cols if c in frame.columns]
    position_df = frame[available].copy()
    position_df = position_df.rename(columns={"pose_x_est": "x", "pose_y_est": "y", "heading_est_rad": "heading_rad"})
    position_df.to_csv(out_dir / "position_points.csv", index=False)

    path_df = path.copy().reset_index(drop=True)
    path_df.index.name = "index"
    path_df.to_csv(out_dir / "position_travel_path.csv")

    if not path_df.empty:
        dx = path_df["x"].diff().fillna(0.0)
        dy = path_df["y"].diff().fillna(0.0)
        travel_distance = float(np.sqrt((dx * dx) + (dy * dy)).sum())
        summary = [
            f"Samples: {len(path_df)}",
            f"Path length: {travel_distance:.4f} m",
            f"Final position x: {path_df['x'].iloc[-1]:.4f} m",
            f"Final position y: {path_df['y'].iloc[-1]:.4f} m",
        ]
        (out_dir / "position_summary.txt").write_text("\n".join(summary) + "\n", encoding="utf-8")


def save_kinematics_summary(frame: pd.DataFrame, path: pd.DataFrame, out_dir: Path) -> None:
    lines: list[str] = [
        f"Samples: {len(frame)}",
        f"Total dt: {pd.to_numeric(frame.get('dt_s', pd.Series(dtype=float)), errors='coerce').fillna(0.0).sum():.3f} s",
    ]

    if {"accel_x_world_ms2", "accel_y_world_ms2"}.issubset(frame.columns):
        ax = pd.to_numeric(frame["accel_x_world_ms2"], errors="coerce").fillna(0.0)
        ay = pd.to_numeric(frame["accel_y_world_ms2"], errors="coerce").fillna(0.0)
        ax_raw = pd.to_numeric(frame.get("accel_x_world_ms2_raw", pd.Series(dtype=float)), errors="coerce").fillna(0.0)
        ay_raw = pd.to_numeric(frame.get("accel_y_world_ms2_raw", pd.Series(dtype=float)), errors="coerce").fillna(0.0)
        amag = np.sqrt((ax * ax) + (ay * ay))
        amag_raw = np.sqrt((ax_raw * ax_raw) + (ay_raw * ay_raw))
        accel_inlier_pct = 100.0
        if "accel_inlier" in frame.columns:
            accel_inlier_pct = float(pd.to_numeric(frame["accel_inlier"], errors="coerce").fillna(0.0).mean() * 100.0)
        lines.extend([
            "",
            "[Acceleration]",
            f"Inlier rate (±1σ rule): {accel_inlier_pct:.2f}%",
            f"First-pass mean/std |ax|(raw): {pd.to_numeric(frame.get('accel_x_mean_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f} / {pd.to_numeric(frame.get('accel_x_std_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f}",
            f"First-pass mean/std |ay|(raw): {pd.to_numeric(frame.get('accel_y_mean_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f} / {pd.to_numeric(frame.get('accel_y_std_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f}",
            f"Mean ax: {ax.mean():.4f} m/s^2",
            f"Mean ay: {ay.mean():.4f} m/s^2",
            f"Std ax: {ax.std():.4f} m/s^2",
            f"Std ay: {ay.std():.4f} m/s^2",
            f"Pre-filter ax min/max: {ax_raw.min():.4f} / {ax_raw.max():.4f} m/s^2",
            f"Post-filter ax min/max: {ax.min():.4f} / {ax.max():.4f} m/s^2",
            f"Pre-filter ay min/max: {ay_raw.min():.4f} / {ay_raw.max():.4f} m/s^2",
            f"Post-filter ay min/max: {ay.min():.4f} / {ay.max():.4f} m/s^2",
            f"Pre-filter |a| min/max: {amag_raw.min():.4f} / {amag_raw.max():.4f} m/s^2",
            f"Post-filter |a| min/max: {amag.min():.4f} / {amag.max():.4f} m/s^2",
            f"Mean |a|: {amag.mean():.4f} m/s^2",
            f"Max |a|: {amag.max():.4f} m/s^2",
        ])

    if {"vel_x_est_mps", "vel_y_est_mps", "speed_est_mps"}.issubset(frame.columns):
        vx = pd.to_numeric(frame["vel_x_est_mps"], errors="coerce").fillna(0.0)
        vy = pd.to_numeric(frame["vel_y_est_mps"], errors="coerce").fillna(0.0)
        vx_raw = pd.to_numeric(frame.get("vel_x_est_mps_raw", pd.Series(dtype=float)), errors="coerce").fillna(0.0)
        vy_raw = pd.to_numeric(frame.get("vel_y_est_mps_raw", pd.Series(dtype=float)), errors="coerce").fillna(0.0)
        speed = pd.to_numeric(frame["speed_est_mps"], errors="coerce").fillna(0.0)
        speed_raw = np.sqrt((vx_raw * vx_raw) + (vy_raw * vy_raw))
        vel_inlier_pct = 100.0
        if "velocity_inlier" in frame.columns:
            vel_inlier_pct = float(pd.to_numeric(frame["velocity_inlier"], errors="coerce").fillna(0.0).mean() * 100.0)
        lines.extend([
            "",
            "[Velocity]",
            f"Inlier rate (±1σ rule): {vel_inlier_pct:.2f}%",
            f"First-pass mean/std |vx|(raw): {pd.to_numeric(frame.get('vel_x_mean_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f} / {pd.to_numeric(frame.get('vel_x_std_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f}",
            f"First-pass mean/std |vy|(raw): {pd.to_numeric(frame.get('vel_y_mean_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f} / {pd.to_numeric(frame.get('vel_y_std_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f}",
            f"Mean vx: {vx.mean():.4f} m/s",
            f"Mean vy: {vy.mean():.4f} m/s",
            f"Mean speed: {speed.mean():.4f} m/s",
            f"Median speed: {speed.median():.4f} m/s",
            f"P90 speed: {speed.quantile(0.90):.4f} m/s",
            f"Pre-filter vx min/max: {vx_raw.min():.4f} / {vx_raw.max():.4f} m/s",
            f"Post-filter vx min/max: {vx.min():.4f} / {vx.max():.4f} m/s",
            f"Pre-filter vy min/max: {vy_raw.min():.4f} / {vy_raw.max():.4f} m/s",
            f"Post-filter vy min/max: {vy.min():.4f} / {vy.max():.4f} m/s",
            f"Pre-filter speed min/max: {speed_raw.min():.4f} / {speed_raw.max():.4f} m/s",
            f"Post-filter speed min/max: {speed.min():.4f} / {speed.max():.4f} m/s",
            f"Max speed: {speed.max():.4f} m/s",
            f"Final speed: {speed.iloc[-1]:.4f} m/s",
        ])

    if not path.empty:
        dx = path["x"].diff().fillna(0.0)
        dy = path["y"].diff().fillna(0.0)
        segment = np.sqrt((dx * dx) + (dy * dy))
        pos_x_raw = pd.to_numeric(frame.get("pose_x_est_raw", pd.Series(dtype=float)), errors="coerce").fillna(0.0)
        pos_y_raw = pd.to_numeric(frame.get("pose_y_est_raw", pd.Series(dtype=float)), errors="coerce").fillna(0.0)
        pos_x_raw = pos_x_raw - pos_x_raw.iloc[0]
        pos_y_raw = pos_y_raw - pos_y_raw.iloc[0]
        raw_r = np.sqrt((pos_x_raw * pos_x_raw) + (pos_y_raw * pos_y_raw))
        filt_r = np.sqrt((path["x"] * path["x"]) + (path["y"] * path["y"]))
        pos_inlier_pct = 100.0
        if "position_inlier" in frame.columns:
            pos_inlier_pct = float(pd.to_numeric(frame["position_inlier"], errors="coerce").fillna(0.0).mean() * 100.0)
        lines.extend([
            "",
            "[Position]",
            f"Inlier rate (±1σ rule): {pos_inlier_pct:.2f}%",
            f"First-pass mean/std |x|(raw): {pd.to_numeric(frame.get('pos_x_mean_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f} / {pd.to_numeric(frame.get('pos_x_std_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f}",
            f"First-pass mean/std |y|(raw): {pd.to_numeric(frame.get('pos_y_mean_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f} / {pd.to_numeric(frame.get('pos_y_std_raw', pd.Series([0.0])), errors='coerce').iloc[0]:.4f}",
            f"Pre-filter x min/max: {pos_x_raw.min():.4f} / {pos_x_raw.max():.4f} m",
            f"Post-filter x min/max: {path['x'].min():.4f} / {path['x'].max():.4f} m",
            f"Pre-filter y min/max: {pos_y_raw.min():.4f} / {pos_y_raw.max():.4f} m",
            f"Post-filter y min/max: {path['y'].min():.4f} / {path['y'].max():.4f} m",
            f"Pre-filter radial min/max: {raw_r.min():.4f} / {raw_r.max():.4f} m",
            f"Post-filter radial min/max: {filt_r.min():.4f} / {filt_r.max():.4f} m",
            f"Path length: {float(segment.sum()):.4f} m",
            f"Final position x: {float(path['x'].iloc[-1]):.4f} m",
            f"Final position y: {float(path['y'].iloc[-1]):.4f} m",
            f"Max radial distance: {float(np.sqrt((path['x'] * path['x']) + (path['y'] * path['y'])).max()):.4f} m",
        ])

    (out_dir / "kinematics_summary.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")


def process_file(path: Path) -> None:
    output_dir = path.parent
    output_dir.mkdir(parents=True, exist_ok=True)

    boundary_dir = output_dir / "boundary data"
    obstacle_dir = output_dir / "obstacle data"
    travel_dir = output_dir / "travel data"

    boundary_dir.mkdir(parents=True, exist_ok=True)
    obstacle_dir.mkdir(parents=True, exist_ok=True)
    travel_dir.mkdir(parents=True, exist_ok=True)

    for stale_name in ["topdown_depth_map.png", "z_depth_profile.png", "3d_point_cloud.png", "distance_vs_angle.png"]:
        stale_path = output_dir / stale_name
        if stale_path.exists():
            stale_path.unlink()

    for stale_name in [
        "travel_map.png",
        "travel_map_comparison.png",
        "travel_pose_current.csv",
        "travel_pose_reconstructed.csv",
        "travel_map_world_xy_every_point.png",
        "travel_map_world_xy_every_3rd.png",
        "travel_map_world_xy_every_10th.png",
        "travel_map_world_xy_every_20th.png",
        "travel_world_xy_every_point.csv",
        "travel_world_xy_every_3rd.csv",
        "travel_world_xy_every_10th.csv",
        "travel_world_xy_every_20th.csv",
    ]:
        stale_path = travel_dir / stale_name
        if stale_path.exists():
            stale_path.unlink()

    stale_boundary_compare = boundary_dir / "boundary_map_with_travel_overlay_comparison.png"
    if stale_boundary_compare.exists():
        stale_boundary_compare.unlink()

    frame = apply_controlled_run_transform(parse_map_dump(path))
    frame_pose = estimate_pose_from_logged_data(frame)
    frame_estimated = reproject_obstacles_from_estimated_pose(frame_pose)

    frame_estimated.to_csv(output_dir / "processed_points_relative.csv", index=False)
    frame_estimated.to_csv(obstacle_dir / "obstacle_points_estimated.csv", index=False)

    save_velocity_artifacts(frame_estimated, travel_dir)

    position_path = build_position_travel_path(frame_estimated)
    save_position_artifacts(frame_estimated, position_path, travel_dir)
    save_kinematics_summary(frame_estimated, position_path, travel_dir)

    travel_pose_est = frame_estimated[["index", "timestamp_ms", "pose_x_est", "pose_y_est", "heading_est_rad"]].copy()
    travel_pose_est = travel_pose_est.rename(columns={"pose_x_est": "x", "pose_y_est": "y", "heading_est_rad": "heading_rad"})
    travel_pose_est.to_csv(travel_dir / "travel_pose_estimated.csv", index=False)

    summarize(frame_estimated, path, output_dir)
    plot_obstacle_map_2d(frame_estimated, obstacle_dir)
    plot_obstacle_map_3d(frame_estimated, obstacle_dir)
    plot_distance_histogram(frame_estimated, obstacle_dir)
    plot_position_travel_map(position_path, travel_dir)
    plot_velocity_graph(frame_estimated, travel_dir)
    plot_boundary_map_lines(frame_estimated, boundary_dir, position_path)


def main() -> None:
    LOG_DIR.mkdir(parents=True, exist_ok=True)
    files = sorted(LOG_DIR.glob("map_dump_*.csv"))
    files.extend(sorted(LOG_DIR.glob("**/*_map.csv")))
    files = sorted(set(files))
    if not files:
        raise FileNotFoundError(f"No map dump csv files found in {LOG_DIR}")

    for csv_path in files:
        process_file(csv_path)

    print(f"Generated map visualizations for {len(files)} files in {LOG_DIR}")


if __name__ == "__main__":
    main()
