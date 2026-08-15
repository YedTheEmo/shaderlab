shaderlab_add_tool(shaderlab shaderlab.cpp)
target_link_libraries(shaderlab
  PRIVATE
    shaderlab_cli
    shaderlab_compile
    shaderlab_discovery
    shaderlab_interface
    shaderlab_render
    shaderlab_runtime
    shaderlab_window
    shaderlab_watch
    Vulkan::Vulkan)

add_custom_command(TARGET shaderlab POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "$<TARGET_FILE:SDL3::SDL3-shared>"
    "$<TARGET_FILE_DIR:shaderlab>"
  COMMENT "Copying SDL3.dll next to shaderlab")
