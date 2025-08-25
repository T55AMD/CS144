cmake_minimum_required(VERSION 3.24.2)
project(minnow CXX)

# ✅ 禁止在源码目录构建
if(${PROJECT_SOURCE_DIR} STREQUAL ${CMAKE_BINARY_DIR})
  message(FATAL_ERROR "Minnow must be built outside its source directory, e.g. `cmake -B build`.")
endif()

# ✅ 设置构建选项
option(ENABLE_PROFILING "Enable profiling flags for hotspot analysis" OFF)

# ✅ 设置构建类型（默认使用 RelWithDebInfo）
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# ✅ 设置编译器标志
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ✅ Profiling 支持（gprof/perf）
if(ENABLE_PROFILING)
  message(STATUS "Profiling enabled: adding -pg and debug symbols")
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pg -g")
  set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -pg")
endif()

# ✅ Unix Makefiles 并行构建脚本
if(${CMAKE_GENERATOR} STREQUAL "Unix Makefiles")
  set(CMAKE_MAKE_PROGRAM "${PROJECT_SOURCE_DIR}/scripts/make-parallel.sh" CACHE STRING "" FORCE)
endif()

# ✅ 包含模块化配置
include(etc/build_type.cmake)
include(etc/cflags.cmake)
include(etc/scanners.cmake)
include(etc/tests.cmake)

# ✅ 添加头文件路径
include_directories("${PROJECT_SOURCE_DIR}/util")
include_directories("${PROJECT_SOURCE_DIR}/src")

# ✅ 添加子目录
add_subdirectory("${PROJECT_SOURCE_DIR}/util")
add_subdirectory("${PROJECT_SOURCE_DIR}/src")
add_subdirectory("${PROJECT_SOURCE_DIR}/tests")
add_subdirectory("${PROJECT_SOURCE_DIR}/apps")

# ✅ 导出编译命令（用于 clang-tidy / IDE）
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
