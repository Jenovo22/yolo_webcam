cmake_minimum_required(VERSION 3.16)
project(linux_cam_ncnn LANGUAGES CXX)
find_package(ncnn REQUIRED CONFIG)
find_package(Threads REQUIRED)

add_library(linux_cam_ncnn SHARED bridge.cpp)
target_link_libraries(linux_cam_ncnn PRIVATE ncnn)
target_compile_features(linux_cam_ncnn PRIVATE cxx_std_11)
set_target_properties(linux_cam_ncnn PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_executable(linux_cam_daemon
  daemon/main.cpp
  daemon/v4l2_camera.cpp
  daemon/detector.cpp
  daemon/tracker.cpp
  daemon/cpu_monitor.cpp
  daemon/yolofastestv2.cpp
  daemon/isa_probe.cpp
  daemon/http_server.cpp
  daemon/runtime.cpp
)
target_link_libraries(linux_cam_daemon PRIVATE ncnn Threads::Threads)
target_compile_features(linux_cam_daemon PRIVATE cxx_std_17)

if(C906)
  target_compile_definitions(linux_cam_ncnn PRIVATE LC_TARGET_C906=1)
  target_compile_definitions(linux_cam_daemon PRIVATE LC_TARGET_C906=1)
  target_link_options(linux_cam_ncnn PRIVATE -static-libstdc++ -static-libgcc)
  target_link_options(linux_cam_daemon PRIVATE -static-libstdc++ -static-libgcc)
elseif(LC_C906_NOVEC)
  target_compile_definitions(linux_cam_ncnn PRIVATE LC_TARGET_C906_NOVEC=1)
  target_compile_definitions(linux_cam_daemon PRIVATE LC_TARGET_C906_NOVEC=1)
elseif(LC_RISCV_SCALAR)
  target_compile_definitions(linux_cam_ncnn PRIVATE LC_TARGET_SCALAR=1)
  target_compile_definitions(linux_cam_daemon PRIVATE LC_TARGET_SCALAR=1)
elseif(LC_RPI4_ARM64)
  find_package(OpenMP REQUIRED)
  target_compile_definitions(linux_cam_ncnn PRIVATE LC_TARGET_RPI4_ARM64=1)
  target_compile_definitions(linux_cam_daemon PRIVATE LC_TARGET_RPI4_ARM64=1)
  target_link_libraries(linux_cam_ncnn PRIVATE OpenMP::OpenMP_CXX)
  target_link_libraries(linux_cam_daemon PRIVATE OpenMP::OpenMP_CXX)
endif()

install(TARGETS linux_cam_ncnn LIBRARY DESTINATION lib)
install(TARGETS linux_cam_daemon RUNTIME DESTINATION bin)

option(LINUX_CAM_BUILD_TESTS "Build focused native decoder tests" OFF)
if(LINUX_CAM_BUILD_TESTS)
  enable_testing()
  add_executable(test_mjpeg_dht
    tests/test_mjpeg_dht.cpp
    daemon/v4l2_camera.cpp
  )
  target_link_libraries(test_mjpeg_dht PRIVATE ncnn Threads::Threads)
  target_compile_features(test_mjpeg_dht PRIVATE cxx_std_17)
  add_test(NAME mjpeg_dht COMMAND test_mjpeg_dht)
  add_executable(test_inference_only
    tests/test_inference_only.cpp
    daemon/runtime.cpp
    daemon/http_server.cpp
    daemon/v4l2_camera.cpp
    daemon/detector.cpp
    daemon/tracker.cpp
    daemon/cpu_monitor.cpp
    daemon/yolofastestv2.cpp
    daemon/isa_probe.cpp
  )
  target_link_libraries(test_inference_only PRIVATE ncnn Threads::Threads)
  target_compile_features(test_inference_only PRIVATE cxx_std_17)
  add_test(NAME inference_only COMMAND test_inference_only "${CMAKE_CURRENT_SOURCE_DIR}/..")
  add_executable(test_yolofastestv2 tests/test_yolofastestv2.cpp daemon/detector.cpp daemon/yolofastestv2.cpp)
  target_link_libraries(test_yolofastestv2 PRIVATE ncnn Threads::Threads)
  target_compile_features(test_yolofastestv2 PRIVATE cxx_std_17)
  add_test(NAME yolofastestv2 COMMAND test_yolofastestv2 "${CMAKE_CURRENT_SOURCE_DIR}/..")
  add_executable(test_detector_reuse tests/test_detector_reuse.cpp daemon/detector.cpp daemon/yolofastestv2.cpp)
  target_link_libraries(test_detector_reuse PRIVATE ncnn Threads::Threads)
  target_compile_features(test_detector_reuse PRIVATE cxx_std_17)
  add_test(NAME detector_reuse COMMAND test_detector_reuse "${CMAKE_CURRENT_SOURCE_DIR}/..")
  add_executable(test_cpu_monitor tests/test_cpu_monitor.cpp daemon/cpu_monitor.cpp)
  target_link_libraries(test_cpu_monitor PRIVATE Threads::Threads)
  target_compile_features(test_cpu_monitor PRIVATE cxx_std_17)
  add_test(NAME cpu_monitor COMMAND test_cpu_monitor)
  add_executable(test_tracker tests/test_tracker.cpp daemon/tracker.cpp)
  target_link_libraries(test_tracker PRIVATE ncnn Threads::Threads)
  target_compile_features(test_tracker PRIVATE cxx_std_17)
  add_test(NAME tracker COMMAND test_tracker)
  if(LC_RPI4_ARM64)
    foreach(test_target test_mjpeg_dht test_inference_only test_yolofastestv2 test_detector_reuse test_cpu_monitor test_tracker)
      target_compile_definitions(${test_target} PRIVATE LC_TARGET_RPI4_ARM64=1)
      target_link_libraries(${test_target} PRIVATE OpenMP::OpenMP_CXX)
    endforeach()
  endif()
endif()
