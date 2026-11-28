cmake_minimum_required(VERSION 3.16)
project(mystl VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# 头文件库
add_library(mystl INTERFACE)
target_include_directories(mystl INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_compile_features(mystl INTERFACE cxx_std_17)

# 安装：头文件 + 接口目标导出
include(GNUInstallDirs)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(TARGETS mystl EXPORT mystlTargets)
install(EXPORT mystlTargets
    FILE mystlConfig.cmake
    NAMESPACE mystl::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/mystl)

option(MYSTL_BUILD_TESTS "Build unit tests" ON)
option(MYSTL_BUILD_BENCH "Build benchmarks" ON)

if(MYSTL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(MYSTL_BUILD_BENCH)
    add_subdirectory(bench)
endif()
