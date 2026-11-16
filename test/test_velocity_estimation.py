import numpy as np
import pandas as pd

from scripts.map_dump_visualizer import estimate_pose_from_logged_data


def test_velocity_should_use_each_acceleration_sample_with_its_own_dt():
    frame = pd.DataFrame(
        {
            "index": [0, 1, 2, 3, 4],
            "timestamp_ms": [0, 100, 200, 300, 400],
            "distance_m": [0.0, 0.0, 0.0, 0.0, 0.0],
            "scan_angle_rad": [0.0, 0.0, 0.0, 0.0, 0.0],
            "world_x": [0.0, 1.0, 2.0, 3.0, 4.0],
            "world_y": [0.0, 0.0, 0.0, 0.0, 0.0],
        }
    )

    out = estimate_pose_from_logged_data(frame)

    expected = np.zeros(len(frame), dtype=float)
    expected[1:] = out["accel_x_world_ms2"].to_numpy(dtype=float)[1:] * out["dt_s"].to_numpy(dtype=float)[1:]

    np.testing.assert_allclose(out["vel_x_est_mps_raw"].to_numpy(dtype=float), expected, rtol=1e-6, atol=1e-6)
