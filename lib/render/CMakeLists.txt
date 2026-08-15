shaderlab_add_library(render Renderer.cpp)
target_link_libraries(shaderlab_render
  PUBLIC
    shaderlab_compile
    shaderlab_interface
    shaderlab_runtime
    shaderlab_window
    shaderlab_Support
    Vulkan::Vulkan)
