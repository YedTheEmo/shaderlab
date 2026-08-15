//===- Runtime.cpp --------------------------------------------------------===//
//
// Implementation of the runtime facilities.
//
//===----------------------------------------------------------------------===//
#include "shaderlab/runtime/Runtime.h"

#include <chrono>

namespace shaderlab::runtime {

class Clock::impl {
public:
  impl() : start(std::chrono::steady_clock::now()) {}

  double elapsedSeconds() const {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(now - start).count();
  }

private:
  std::chrono::steady_clock::time_point start;
};

Clock::Clock() : pimpl(new impl()) {}

double Clock::elapsedSeconds() const {
  return pimpl->elapsedSeconds();
}

EnvironmentData makeEnvironment(uint32_t width, uint32_t height,
                                double elapsedSeconds, uint32_t frameIndex) {
  EnvironmentData data;
  data.resolution[0] = static_cast<float>(width);
  data.resolution[1] = static_cast<float>(height);
  data.time = static_cast<float>(elapsedSeconds);
  data.frame = frameIndex;
  return data;
}

} // namespace shaderlab::runtime
