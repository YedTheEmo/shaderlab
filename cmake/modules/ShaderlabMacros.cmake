# ShaderlabMacros.cmake - build helpers for shaderlab.
#
# shaderlab follows LLVM conventions: one static library per component in
# lib/<component>/, public headers under include/shaderlab/<component>/,
# and the executable in tools/<name>/.

# shaderlab_add_library(<name> <sources...>)
#
#   Creates the static library target shaderlab_<name> with the public
#   include directory attached.
function(shaderlab_add_library name)
  set(_target "shaderlab_${name}")
  add_library(${_target} STATIC ${ARGN})
  target_include_directories(${_target}
    PUBLIC "${SHADERLAB_SOURCE_DIR}/include")
  target_compile_features(${_target} PUBLIC cxx_std_20)
  target_compile_options(${_target} PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive- /Zc:__cplusplus /D_CRT_SECURE_NO_WARNINGS>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra>)
endfunction()

# shaderlab_add_tool(<name> <sources...>)
#
#   Creates the executable target <name>.
function(shaderlab_add_tool name)
  add_executable(${name} ${ARGN})
  target_include_directories(${name} PRIVATE "${SHADERLAB_SOURCE_DIR}/include")
  target_compile_features(${name} PRIVATE cxx_std_20)
  target_compile_options(${name} PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive- /Zc:__cplusplus /D_CRT_SECURE_NO_WARNINGS>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra>)
endfunction()
