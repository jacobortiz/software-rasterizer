cmake_minimum_required(VERSION 3.16)
project(rasterizer CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(rasterizer main.cpp)

if(MSVC)
  target_compile_options(rasterizer PRIVATE /W4)
else()
  target_compile_options(rasterizer PRIVATE -Wall -Wextra -Wpedantic)
endif()
