add_library(executor SHARED
  dllmain.cpp
  offsets.cpp
  luau_api.cpp
  http_bridge.cpp
)
target_include_directories(executor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(executor PRIVATE winhttp)
set_target_properties(executor PROPERTIES OUTPUT_NAME "executor")
