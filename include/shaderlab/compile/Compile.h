//===- Compile.h ----------------------------------------------------------===//
//
// Shader compilation for shaderlab.
//
// shaderlab compiles shader source to SPIR-V by invoking an external shader
// compiler binary (slangc). shaderlab does not implement a shader compiler
// itself; the compile module is the single boundary that a new frontend
// (GLSL, HLSL, ...) would plug into.
//
//===----------------------------------------------------------------------===//
#ifndef SHADERLAB_COMPILE_COMPILE_H
#define SHADERLAB_COMPILE_COMPILE_H

#include "shaderlab/Support/Error.h"
#include "shaderlab/discovery/Discovery.h"

#include <cstdint>
#include <string>
#include <vector>

namespace shaderlab::compile {

/// A single SPIR-V stage produced by the compiler frontend.
struct CompiledShader {
  /// Path of the source file, or empty for a generated shader.
  std::string sourcePath;

  /// Stage name as passed to the compiler: "vertex" or "fragment".
  std::string stage;

  /// SPIR-V binary as 32-bit words.
  std::vector<uint32_t> spirv;
};

/// The vertex and fragment stages of the compiled program.
struct CompiledProgram {
  CompiledShader vertex;
  CompiledShader fragment;
};

struct Options {
  /// Path to the slangc executable.
  std::string slangcPath;
};

/// Locates the slangc executable. When \p Hint is non-empty it must name an
/// existing file. Otherwise the PATH is searched, then the Vulkan SDK
/// installation.
Expected<std::string> findSlangc(const std::string &hint);

/// The default fullscreen-quad vertex shader used when the project has no
/// vertex shader file.
const char *getDefaultVertexSource();

/// Compiles the shader program discovered in \p Program to SPIR-V.
Expected<CompiledProgram> compileProgram(const discovery::Program &program,
                                         const Options &options);

} // namespace shaderlab::compile

#endif // SHADERLAB_COMPILE_COMPILE_H
