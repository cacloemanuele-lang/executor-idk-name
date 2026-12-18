cmake_minimum_required(VERSION 3.20)
add_executable(TrackerWorkspace WIN32 main.cpp resources.rc)
add_dependencies(TrackerWorkspace executor)
add_custom_command(TARGET TrackerWorkspace PRE_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_FILE:executor>
    ${CMAKE_CURRENT_SOURCE_DIR}/executor.dll
)
target_compile_definitions(TrackerWorkspace PRIVATE UNICODE _UNICODE)
target_link_libraries(TrackerWorkspace PRIVATE user32 gdi32 kernel32)
