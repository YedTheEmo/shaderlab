//===- Interface.h --------------------------------------------------------===//
//
// Shader interface inference for shaderlab.
//
// The interface module understands enough about the compiled SPIR-V to
// construct the Vulkan pipeline and provide the resources shaders expect.
// In the initial version the environment is fixed and documented, so the
// inference is deterministic; this module is the boundary where full SPIR-V
// reflection would slot in later.
//
//===----------------------------------------------------------------------===//
#ifndef SHADERLAB_INTERFACE_INTERFACE_H
#define SHADERLAB_INTERFACE_INTERFACE_H

#include "shaderlab/Support/Error.h"
#include "shaderlab/compile/Compile.h"

#include <cstdint>
#include <vector>

namespace shaderlab::interface {

/// A vertex attribute consumed by the vertex shader.
struct VertexAttribute {
  uint32_t location = 0;
  uint32_t offsetBytes = 0;
  uint32_t sizeBytes = 0;

  bool operator==(const VertexAttribute &other) const {
    return location == other.location && offsetBytes == other.offsetBytes &&
           sizeBytes == other.sizeBytes;
  }
};

/// Descriptor binding of the shaderlab environment block.
struct EnvironmentBinding {
  uint32_t set = 0;
  uint32_t binding = 0;
  uint32_t sizeBytes = 0;
};

/// The interface of the compiled program.
struct ProgramInterface {
  /// Byte stride of the vertex buffer feeding the vertex shader.
  uint32_t vertexStrideBytes = 0;

  /// Vertex attributes, in binding order.
  std::vector<VertexAttribute> vertexAttributes;

  /// The environment block binding, visible to all stages.
  EnvironmentBinding environment;
};

/// Infers the pipeline interface for \p Program.
Expected<ProgramInterface> infer(const compile::CompiledProgram &program);

} // namespace shaderlab::interface

#endif // SHADERLAB_INTERFACE_INTERFACE_H
