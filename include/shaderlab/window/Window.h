//===- Window.h -----------------------------------------------------------===//
//
// Windowing abstraction for shaderlab.
//
// SDL is an implementation detail: it is used to create windows and Vulkan
// surfaces without platform-specific Win32/X11/Wayland code, but it is not
// part of the user-facing model of shaderlab.
//
//===----------------------------------------------------------------------===//
#ifndef SHADERLAB_WINDOW_WINDOW_H
#define SHADERLAB_WINDOW_WINDOW_H

#include "shaderlab/Support/Error.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Forward declarations matching vulkan_core.h; safe to coexist with a full
// <vulkan/vulkan.h> include.
typedef struct VkInstance_T *VkInstance;
typedef struct VkSurfaceKHR_T *VkSurfaceKHR;

namespace shaderlab::window {

struct Options {
  std::string title = "shaderlab";
  uint32_t width = 1280;
  uint32_t height = 720;
  bool fullscreen = false;
};

/// Vulkan instance extensions required to present through the window system.
std::vector<const char *> getRequiredInstanceExtensions();

class Window {
public:
  virtual ~Window() = default;

  /// Creates the Vulkan presentation surface for this window.
  virtual VkSurfaceKHR createSurface(VkInstance instance) = 0;

  /// Processes window system events.
  virtual void pollEvents() = 0;

  /// True when the user asked the window to close.
  virtual bool shouldClose() const = 0;

  /// The current drawable size in pixels.
  virtual uint32_t getWidth() const = 0;
  virtual uint32_t getHeight() const = 0;
};

Expected<std::unique_ptr<Window>> create(const Options &options);

} // namespace shaderlab::window

#endif // SHADERLAB_WINDOW_WINDOW_H
