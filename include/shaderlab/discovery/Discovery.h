//===- Discovery.h --------------------------------------------------------===//
//
// Source discovery for shaderlab.
//
// shaderlab discovers the shader sources that make up the program from the
// project directory. The conventional layout is:
//
//   project/
//   ├── vertex.slang
//   └── fragment.slang
//
// The vertex stage is optional; when it is missing, shaderlab supplies its
// own fullscreen-quad vertex shader.
//
//===----------------------------------------------------------------------===//
#ifndef SHADERLAB_DISCOVERY_DISCOVERY_H
#define SHADERLAB_DISCOVERY_DISCOVERY_H

#include "shaderlab/Support/Error.h"

#include <string>

namespace shaderlab::discovery {

/// The set of shader source files that constitute the program.
struct Program {
  /// Absolute path of the project directory.
  std::string directory;

  /// Path to the vertex shader source, or empty when the project relies on
  /// shaderlab's default fullscreen-quad vertex shader.
  std::string vertexSource;

  /// Path to the fragment shader source. Always present on success.
  std::string fragmentSource;
};

/// Scans \p Directory for the shader sources of the program.
///
/// Stage files are matched in a fixed language-preference order (slang,
/// glsl, hlsl, then conventional stage suffixes). Errors when the directory
/// does not exist or no fragment shader is found.
Expected<Program> discover(const std::string &directory);

} // namespace shaderlab::discovery

#endif // SHADERLAB_DISCOVERY_DISCOVERY_H
