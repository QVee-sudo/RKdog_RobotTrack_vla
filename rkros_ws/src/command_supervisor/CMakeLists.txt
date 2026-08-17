cmake_minimum_required(VERSION 3.8)
project(command_supervisor)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(diagnostic_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)

add_library(supervisor_core
  src/supervisor_core.cpp
)
target_compile_features(supervisor_core PUBLIC cxx_std_17)
target_include_directories(supervisor_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

add_executable(command_supervisor_node
  src/command_supervisor_node.cpp
)
target_compile_features(command_supervisor_node PRIVATE cxx_std_17)
target_link_libraries(command_supervisor_node supervisor_core)
ament_target_dependencies(command_supervisor_node
  diagnostic_msgs
  geometry_msgs
  rclcpp
  std_msgs
  std_srvs
)

if(BUILD_TESTING)
  enable_testing()
  find_package(launch_testing_ament_cmake REQUIRED)
  add_executable(supervisor_core_test
    test/supervisor_core_test.cpp
  )
  target_compile_features(supervisor_core_test PRIVATE cxx_std_17)
  target_link_libraries(supervisor_core_test supervisor_core)
  add_test(NAME supervisor_core_test COMMAND supervisor_core_test)
  add_launch_test(test/test_command_supervisor_node.py TIMEOUT 30)
endif()

install(TARGETS supervisor_core
  EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)
install(TARGETS command_supervisor_node
  DESTINATION lib/${PROJECT_NAME}
)
install(DIRECTORY include/
  DESTINATION include
)

ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)
ament_export_include_directories(include)
ament_package()
