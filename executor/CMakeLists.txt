add_library(executor SHARED
  dllmain.cpp
  offsets.cpp
  luau_api.cpp
  http_bridge.cpp
  astrix.rc
)

target_include_directories(executor PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/..
)
target_link_libraries(executor PRIVATE wininet)

set_target_properties(executor PROPERTIES OUTPUT_NAME "Astrix")
set_property(TARGET executor PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
