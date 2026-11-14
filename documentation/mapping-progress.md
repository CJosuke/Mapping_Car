# Mapping progress

This note summarises the current stage of the mapping work using the live examples already saved in the `bluetooth_logs` directory. The maps below are representative outputs from recent data captures and show the different mapping views currently used for debugging and analysis.

## 1. Obstacle map (2D)

The 2D obstacle map is the main view for seeing where the robot has detected nearby objects relative to its start position.

![2D obstacle map](images/obstacle_map_2d_190750.png)

This example is taken from the `mapped data _190750` capture, which is the second-most-recent saved run. The black dot marks the start point, and the colored points represent observed lidar hits relative to the robot origin. The color scale shows range in centimeters.

## 2. Obstacle map (3D)

The 3D version adds the vertical component so the map can be checked for height variation and uneven surfaces as well as planar obstacles.

![3D obstacle map](images/obstacle_map_3d_190750.png)

This view is useful when checking whether the robot is measuring walls, raised features, or floor-level clutter at different z offsets. It helps confirm that the obstacle positions are being generated from the robot-relative pose and heading, rather than from a raw stepper count alone.

## 3. Travel path map

The travel map shows the approximate motion path of the robot from the starting point, based on the IMU-based pose estimate.

![Travel map](images/travel_map_190750.png)

This gives a quick sense of whether the robot stayed on the expected path or drifted during the run. It helps validate the estimated heading and position data before relying on it for obstacle placement.

## 4. Distance distribution

The histogram shows the spread of lidar readings captured during a session.

![Distance histogram](images/distance_histogram_190750.png)

This is useful for spotting whether the sensor is mostly seeing close-range objects, long-range walls, or whether the sweep is producing a healthy distribution of distances.

## Current status

The mapping pipeline is currently functioning with three key views:

1. 2D obstacle map for immediate spatial interpretation
2. 3D obstacle map for vertical structure checking
3. Travel map for trajectory tracking and drift validation

The generated outputs in `bluetooth_logs/` are working examples of the current logic. The robot-relative mapping is based on the first point as the origin and uses IMU heading together with the lidar measurements to estimate obstacle position. That approach is the current standard for the project and is reflected in the example maps above.

## Example datasets

The current saved datasets in `bluetooth_logs` include:

- `mapped data _184657`
- `mapped data _184802`
- `mapped data _190750`
- `mapped data _192738`

These are the main comparison points for validating whether the obstacle geometry and robot path remain stable across different runs.
