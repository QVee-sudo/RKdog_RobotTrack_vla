cmake_minimum_required(VERSION 3.8)
project(robottrack_bringup)

find_package(ament_cmake REQUIRED)

if(BUILD_TESTING)
  find_package(launch_testing_ament_cmake REQUIRED)
  add_launch_test(test/test_safe_control_loop.py TIMEOUT 30)
  add_launch_test(test/test_mock_vla_loop.py TIMEOUT 40)
endif()

install(DIRECTORY config launch
  DESTINATION share/${PROJECT_NAME}
)

ament_package()
