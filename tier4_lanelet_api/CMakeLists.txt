cmake_minimum_required(VERSION 3.14)
project(tier4_lanelet_api)

find_package(autoware_cmake REQUIRED)
autoware_package()

ament_auto_add_library(${PROJECT_NAME} SHARED
  src/lanelet_api.cpp
  src/pose_lane_candidates.cpp
)

autoware_agnocast_wrapper_register_node(${PROJECT_NAME}
  PLUGIN "tier4_lanelet_api::LaneletApi"
  EXECUTABLE lanelet_api_node
  ROS2_EXECUTOR SingleThreadedExecutor
  AGNOCAST_EXECUTOR AgnocastOnlyCallbackIsolatedExecutor
)

if(BUILD_TESTING)
  ament_auto_add_gtest(gtest_${PROJECT_NAME}
    test/test_pose_lane_candidates.cpp
  )
  target_include_directories(gtest_${PROJECT_NAME} PRIVATE src)
endif()

ament_auto_package(INSTALL_TO_SHARE config launch)
