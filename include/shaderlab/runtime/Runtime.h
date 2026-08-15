//===- Runtime.h ----------------------------------------------------------===//
//
// Runtime facilities provided to shaders by shaderlab.
//
// The environment block is the language-agnostic contract between shaderlab
// and the shaders it runs. Shaders declare it themselves and consume it via a
// uniform buffer at descriptor set 0, binding 0.
//
//   struct ShaderlabEnvironment {
//     float2 resolution;  // window size in pixels
//     float  time;        // seconds since shaderlab started
//     uint   frame;       // frame index, 0-based
//   };
//   ConstantBuffer<ShaderlabEnvironment> shaderlab;
//
// Layout (std140, 16 bytes):
//   offset 0: float2 resolution
//   offset 8: float  time
//   offset 12: uint   frame
//
//===----------------------------------------------------------------------===//
#ifndef SHADERLAB_RUNTIME_RUNTIME_H
#define SHADERLAB_RUNTIME_RUNTIME_H

#include <cstdint>

namespace shaderlab::runtime {

/// CPU-side mirror of the ShaderlabEnvironment block.
struct EnvironmentData {
  float resolution[2] = {0.0f, 0.0f};
  float time = 0.0f;
  uint32_t frame = 0;
};

static_assert(sizeof(EnvironmentData) == 16,
              "EnvironmentData must match the shader-side block layout");

/// Fills an environment block for the current frame.
EnvironmentData makeEnvironment(uint32_t width, uint32_t height,
                                double elapsedSeconds, uint32_t frameIndex);

/// Measures elapsed time from construction.
class Clock {
public:
  Clock();

  double elapsedSeconds() const;

private:
  class impl;
  impl *pimpl;
};

} // namespace shaderlab::runtime

#endif // SHADERLAB_RUNTIME_RUNTIME_H
