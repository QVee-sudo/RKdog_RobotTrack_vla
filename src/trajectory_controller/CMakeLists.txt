cmake_minimum_required(VERSION 3.8)
project(trajectory_controller)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(robottrack_interfaces REQUIRED)
find_package(nav_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(builtin_interfaces REQUIRED)

add_library(controller_safety
  src/controller_safety.cpp
)
target_compile_features(controller_safety PUBLIC cxx_std_17)
target_include_directories(controller_safety PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

add_library(polyline_lookahead
  src/polyline_lookahead.cpp
)
target_compile_features(polyline_lookahead PUBLIC cxx_std_17)
target_include_directories(polyline_lookahead PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

add_executable(path_follower_node
  src/path_follower_node.cpp
)

target_compile_features(path_follower_node PRIVATE cxx_std_17)
target_link_libraries(path_follower_node controller_safety polyline_lookahead)

ament_target_dependencies(path_follower_node
  rclcpp
  robottrack_interfaces
  nav_msgs
  geometry_msgs
  builtin_interfaces
)

if(BUILD_TESTING)
  enable_testing()
  find_package(ament_cmake_pytest REQUIRED)

  add_executable(controller_safety_test
    test/controller_safety_test.cpp
  )
  target_compile_features(controller_safety_test PRIVATE cxx_std_17)
  target_link_libraries(controller_safety_test controller_safety)
  add_test(NAME controller_safety_test COMMAND controller_safety_test)

  add_executable(polyline_lookahead_test
    test/polyline_lookahead_test.cpp
  )
  target_compile_features(polyline_lookahead_test PRIVATE cxx_std_17)
  target_link_libraries(polyline_lookahead_test polyline_lookahead)
  add_test(NAME polyline_lookahead_test COMMAND polyline_lookahead_test)

  ament_add_pytest_test(controller_node_contract_test
    test/test_node_safety_contract.py
  )
endif()

install(TARGETS controller_safety polyline_lookahead path_follower_node
  EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

install(DIRECTORY include/
  DESTINATION include
)

install(DIRECTORY config launch
  DESTINATION share/${PROJECT_NAME}
)

ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)
ament_export_include_directories(include)

ament_package()
