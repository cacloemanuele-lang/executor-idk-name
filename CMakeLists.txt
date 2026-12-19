cmake_minimum_required(VERSION 3.20)
cmake_policy(SET CMP0091 NEW)

project(TrackerWorkspace CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Forza runtime statico MSVC (/MT in Release, /MTd in Debug) per tutti i target
# (launcher exe + executor DLL). Deve stare PRIMA di add_subdirectory
# così i sottoprogetti lo ereditano.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Windows subsystem for GUI launcher
if(MSVC)
  add_compile_options(/W3 /EHsc)
endif()

add_subdirectory(executor)
add_subdirectory(launcher)
