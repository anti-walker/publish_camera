source install/setup.bash
ros2 run v4l2_ros2 v4l2_publisher --ros-args -p config_file:=config/cameras_config.yaml
