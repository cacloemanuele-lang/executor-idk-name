add_executable(TrackerWorkspace WIN32 main.cpp)
add_dependencies(TrackerWorkspace executor)

target_compile_definitions(TrackerWorkspace PRIVATE UNICODE _UNICODE)
target_link_libraries(TrackerWorkspace PRIVATE user32 gdi32 kernel32 shell32 msimg32)

target_include_directories(TrackerWorkspace PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
set_target_properties(TrackerWorkspace PROPERTIES OUTPUT_NAME "Astrix")
set_property(TARGET TrackerWorkspace PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_custom_command(TARGET TrackerWorkspace POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "$<TARGET_FILE:executor>"
    "$<TARGET_FILE_DIR:TrackerWorkspace>/Astrix.dll"
  COMMENT "Copy Astrix.dll next to Astrix.exe"
)
