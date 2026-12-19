add_executable(TrackerWorkspace WIN32 main.cpp)
add_dependencies(TrackerWorkspace executor)

target_compile_definitions(TrackerWorkspace PRIVATE UNICODE _UNICODE)
target_link_libraries(TrackerWorkspace PRIVATE user32 gdi32 kernel32 shell32 msimg32)

set_property(TARGET TrackerWorkspace PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_custom_command(TARGET TrackerWorkspace POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "$<TARGET_FILE:executor>"
    "$<TARGET_FILE_DIR:TrackerWorkspace>/executor.dll"
  COMMENT "Copy executor.dll next to TrackerWorkspace.exe"
)
