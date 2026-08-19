cmake_minimum_required(VERSION 3.8)
project(robottrack_runtime)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(diagnostic_msgs REQUIRED)
find_package(rclcpp REQUIRED)
find_package(robottrack_interfaces REQUIRED)
find_package(sensor_msgs REQUIRED)

option(ROBOTTRACK_RUNTIME_ENABLE_RKNN "Build the RK1828 RKNN3 inference backend" OFF)
set(ROBOTTRACK_RKNN3_ROOT "" CACHE PATH "Path to the RKNN3 SDK rknpu3 directory")
set(ROBOTTRACK_TOKENIZERS_CPP_ROOT "" CACHE PATH "Path to tokenizers-cpp")

add_library(robottrack_runtime_core SHARED
  src/engine_factory.cpp
  src/image_adapter.cpp
  src/mock_engine.cpp
  src/rknn_assets.cpp
  src/trajectory_adapter.cpp
  src/runtime_core.cpp
  src/runtime_mailbox.cpp
)
target_compile_features(robottrack_runtime_core PUBLIC cxx_std_17)
target_include_directories(robottrack_runtime_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

if(ROBOTTRACK_RUNTIME_ENABLE_RKNN)
  if(NOT ROBOTTRACK_RKNN3_ROOT OR NOT ROBOTTRACK_TOKENIZERS_CPP_ROOT)
    message(FATAL_ERROR
      "RKNN backend requires ROBOTTRACK_RKNN3_ROOT and ROBOTTRACK_TOKENIZERS_CPP_ROOT")
  endif()

  set(ROBOTTRACK_RKNN3_INCLUDE_DIR "${ROBOTTRACK_RKNN3_ROOT}/include")
  set(ROBOTTRACK_RKNN3_LIBRARY
    "${ROBOTTRACK_RKNN3_ROOT}/Linux/aarch64/librknn3_api.so")
  set(ROBOTTRACK_RKNN3_RKCP_LIBRARY
    "${ROBOTTRACK_RKNN3_ROOT}/Linux/aarch64/librknn3_api_rkcp.so")
  set(ROBOTTRACK_TOKENIZERS_INCLUDE_DIR "${ROBOTTRACK_TOKENIZERS_CPP_ROOT}/include")
  set(ROBOTTRACK_TOKENIZERS_CPP_LIBRARY
    "${ROBOTTRACK_TOKENIZERS_CPP_ROOT}/Linux/aarch64/libtokenizers_cpp.a")
  set(ROBOTTRACK_TOKENIZERS_C_LIBRARY
    "${ROBOTTRACK_TOKENIZERS_CPP_ROOT}/Linux/aarch64/libtokenizers_c.a")
  foreach(required_path
      "${ROBOTTRACK_RKNN3_INCLUDE_DIR}/rknn3_api.h"
      "${ROBOTTRACK_RKNN3_INCLUDE_DIR}/float16.h"
      "${ROBOTTRACK_RKNN3_LIBRARY}"
      "${ROBOTTRACK_RKNN3_RKCP_LIBRARY}"
      "${ROBOTTRACK_TOKENIZERS_INCLUDE_DIR}/tokenizers_cpp.h"
      "${ROBOTTRACK_TOKENIZERS_CPP_LIBRARY}"
      "${ROBOTTRACK_TOKENIZERS_C_LIBRARY}")
    if(NOT EXISTS "${required_path}")
      message(FATAL_ERROR "RKNN backend dependency is missing: ${required_path}")
    endif()
  endforeach()

  find_package(Threads REQUIRED)
  add_library(robottrack_minicpm_engine STATIC
    vendor/minicpm_robot_track/robot_track_engine.cpp
    vendor/minicpm_robot_track/robot_track_tokenizer.cpp
  )
  set_target_properties(robottrack_minicpm_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
  target_compile_features(robottrack_minicpm_engine PUBLIC cxx_std_17)
  target_include_directories(robottrack_minicpm_engine
    PUBLIC vendor/minicpm_robot_track
    PRIVATE
      include
      "${ROBOTTRACK_RKNN3_INCLUDE_DIR}"
      "${ROBOTTRACK_TOKENIZERS_INCLUDE_DIR}"
  )
  target_link_libraries(robottrack_minicpm_engine
    PUBLIC
      "${ROBOTTRACK_RKNN3_LIBRARY}"
      "${ROBOTTRACK_TOKENIZERS_CPP_LIBRARY}"
      "${ROBOTTRACK_TOKENIZERS_C_LIBRARY}"
      ${CMAKE_DL_LIBS}
      Threads::Threads
  )
  target_sources(robottrack_runtime_core PRIVATE src/rknn_engine.cpp)
  target_compile_definitions(robottrack_runtime_core PRIVATE ROBOTTRACK_RUNTIME_WITH_RKNN=1)
  target_link_libraries(robottrack_runtime_core PRIVATE robottrack_minicpm_engine)
  install(FILES
    "${ROBOTTRACK_RKNN3_LIBRARY}"
    "${ROBOTTRACK_RKNN3_RKCP_LIBRARY}"
    DESTINATION lib
  )
endif()

add_executable(robottrack_runtime_node src/robottrack_runtime_node.cpp)
target_compile_features(robottrack_runtime_node PRIVATE cxx_std_17)
target_link_libraries(robottrack_runtime_node robottrack_runtime_core)
ament_target_dependencies(robottrack_runtime_node
  diagnostic_msgs
  rclcpp
  robottrack_interfaces
  sensor_msgs
)

if(BUILD_TESTING)
  enable_testing()
  find_package(launch_testing_ament_cmake REQUIRED)
  foreach(test_name
      runtime_core_test image_adapter_test mailbox_test feature_history_test rknn_assets_test
      trajectory_adapter_test)
    add_executable(${test_name} test/${test_name}.cpp)
    target_compile_features(${test_name} PRIVATE cxx_std_17)
    target_link_libraries(${test_name} robottrack_runtime_core)
    add_test(NAME ${test_name} COMMAND ${test_name})
  endforeach()
  add_launch_test(test/test_runtime_faults.py TIMEOUT 30)
endif()

install(TARGETS robottrack_runtime_core
  EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)
install(TARGETS robottrack_runtime_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY include/ DESTINATION include)
install(FILES
  vendor/minicpm_robot_track/LICENSE
  vendor/minicpm_robot_track/PROVENANCE.md
  DESTINATION share/${PROJECT_NAME}/third_party/minicpm_robot_track
)

ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)
ament_export_include_directories(include)
ament_package()
