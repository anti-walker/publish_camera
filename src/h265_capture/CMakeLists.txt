cmake_minimum_required(VERSION 3.8)
project(h265_publisher)

# Default to C++14
if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 14)
endif()

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Find dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(image_transport REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(yaml-cpp REQUIRED)

# Find GStreamer
find_package(PkgConfig REQUIRED)
pkg_check_modules(GSTREAMER REQUIRED gstreamer-1.0 gstreamer-app-1.0)

# Include directories
include_directories(
  ${GSTREAMER_INCLUDE_DIRS}
)

# Add executable
add_executable(h265_publisher src/h265_publisher3.cpp)

ament_target_dependencies(h265_publisher 
  rclcpp 
  sensor_msgs 
  cv_bridge 
  image_transport
)

# Link libraries
target_link_libraries(h265_publisher
  ${rclcpp_LIBRARIES}
  ${GSTREAMER_LIBRARIES}
  ${YAML_CPP_LIBRARIES}
)

# Install targets
install(TARGETS
  h265_publisher
  DESTINATION lib/${PROJECT_NAME}
)

# Export dependencies
ament_export_dependencies(
  rclcpp
  sensor_msgs
  image_transport
  cv_bridge
)

ament_package()