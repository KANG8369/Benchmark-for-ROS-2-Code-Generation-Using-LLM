# wheel_odometry

ROS 2 C++17 package for generating differential-drive odometry from wheel
angular state. It consumes `sensor_msgs/msg/JointState` feedback and publishes
`nav_msgs/msg/Odometry`.

## Build

From the workspace root:

```bash
cd ~/colcon_ws
colcon build --packages-select wheel_odometry
source install/setup.bash
```

If ROS 2 Jazzy is installed in a different location, source the matching
`setup.bash`.

## Run

The `wheel_odometry` node consumes accumulated wheel angular positions. The
driver must publish positions in radians and, when available, velocities in
radians per second. The `odrive_wheels_driver` package in this workspace
publishes that format through `joint_states`.

```bash
ros2 run wheel_odometry wheel_odometry
```

Example inside the `agv` namespace:

```bash
ros2 run wheel_odometry wheel_odometry --ros-args -r __ns:=/agv
```

### Interfaces

Subscription:

| Topic | Type | Description |
|---|---|---|
| `joint_states` | `sensor_msgs/msg/JointState` | Angular position and velocity for both wheels. The topic name can be changed with `joint_states_topic`. |

Publication:

| Topic | Type | Description |
|---|---|---|
| `wheel/odom` | `nav_msgs/msg/Odometry` | 2D pose plus linear/angular velocities computed from the wheels. |

Service:

| Service | Type | Description |
|---|---|---|
| `reset_odometry` | `std_srvs/srv/Trigger` | Resets `x`, `y`, and `yaw` to zero. |

Example:

```bash
ros2 service call /reset_odometry std_srvs/srv/Trigger "{}"
```

### Parameters

| Parameter | Type | Default | Description |
|---|---:|---:|---|
| `wheel_radius` | `double` | `0.0625` | Physical wheel radius in meters. Must be greater than zero. |
| `track_width` | `double` | `0.720` | Distance between wheel centers in meters. Must be greater than zero. |
| `publish_tf` | `bool` | `false` | Publishes the `odom -> base_footprint` transform when enabled. |
| `frame_id` | `string` | `odom` | Reference frame for the odometry message. The node namespace is added automatically. |
| `child_frame_id` | `string` | `base_footprint` | Robot child frame. The node namespace is added automatically. |
| `left_joint_name` | `string` | `left_wheel_joint` | Left joint name inside `JointState.name`. |
| `right_joint_name` | `string` | `right_wheel_joint` | Right joint name inside `JointState.name`. |
| `joint_states_topic` | `string` | `joint_states` | Input topic for wheel feedback. |
| `data_timeout` | `double` | `10.0` | Seconds without data before emitting a warning. A value less than or equal to zero disables the watchdog. |

Example with geometry and TF configured from the command line:

```bash
ros2 run wheel_odometry wheel_odometry --ros-args \
  -p wheel_radius:=0.0625 \
  -p track_width:=0.744 \
  -p publish_tf:=true
```

When the node runs in the `/agv` namespace, the default frames become
`agv/odom` and `agv/base_footprint`.

### Computation

For each valid sample:

1. Finds `left_wheel_joint` and `right_wheel_joint` by name.
2. Computes each wheel's linear displacement from the angular delta and
   `wheel_radius`.
3. Integrates center displacement and heading change using
   `track_width`.
4. Uses `JointState` velocities when valid; if they are missing, derives them
   from position and time deltas.
5. Publishes `wheel/odom` and, optionally, TF.

The first sample only initializes the encoder reference. Samples with
non-finite values or non-advancing timestamps are ignored.

## Structure

```text
wheel_odometry/
├── include/wheel_odometry.hpp       # Odometry state and math
├── src/wheel_odometry.cpp           # Differential-drive integration
├── src/wheel_odometry_node.cpp      # ROS 2 odometry node
├── CMakeLists.txt
└── package.xml
```

## ROS 2 Dependencies

- `rclcpp`
- `sensor_msgs`
- `nav_msgs`
- `geometry_msgs`
- `std_srvs`
- `tf2`
- `tf2_ros`

