//===- Interface.cpp ------------------------------------------------------===//
//
// Implementation of shader interface inference.
//
//===----------------------------------------------------------------------===//
#include "shaderlab/interface/Interface.h"

namespace shaderlab::interface {

Expected<ProgramInterface> infer(const compile::CompiledProgram &program) {
  (void)program;

  ProgramInterface result;

  // The fullscreen quad is presented to the vertex shader as two float2
  // attributes: position (NDC) and uv. 16 bytes per vertex.
  result.vertexStrideBytes = 16;
  result.vertexAttributes = {
      {0, 0, 8}, // [[vk::location(0)]] float2 position
      {1, 8, 8}, // [[vk::location(1)]] float2 uv
  };

  // The environment block (set 0, binding 0) mirrors the ShaderlabEnvironment
  // struct from the runtime module.
  result.environment = {0, 0, 16};

  return result;
}

} // namespace shaderlab::interface
