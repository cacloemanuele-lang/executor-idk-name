cmake_minimum_required(VERSION 3.20)
project(TrackerWorkspace CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows subsystem for GUI launcher
if(MSVC)
  add_compile_options(/W3 /EHsc)
endif()

add_subdirectory(executor)
add_subdirectory(launcher)
