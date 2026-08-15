//===- Window.cpp ---------------------------------------------------------===//
//
// SDL3 implementation of the windowing abstraction.
//
//===----------------------------------------------------------------------===//
#include "shaderlab/window/Window.h"

#include <vulkan/vulkan.h>

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <string>

namespace shaderlab::window {

namespace {

class SDLWindow final : public Window {
public:
  SDLWindow(SDL_Window *win) : win(win) {}

  ~SDLWindow() override {
    SDL_DestroyWindow(win);
  }

  VkSurfaceKHR createSurface(VkInstance instance) override {
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if (!SDL_Vulkan_CreateSurface(win, instance, nullptr, &surface))
      return VK_NULL_HANDLE;
    return surface;
  }

  void pollEvents() override {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT) {
        quit = true;
      } else if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                 event.window.windowID == SDL_GetWindowID(win)) {
        quit = true;
      }
    }
  }

  bool shouldClose() const override {
    return quit;
  }

  uint32_t getWidth() const override {
    int w = 0;
    int h = 0;
    SDL_GetWindowSizeInPixels(win, &w, &h);
    return static_cast<uint32_t>(w > 0 ? w : 0);
  }

  uint32_t getHeight() const override {
    int w = 0;
    int h = 0;
    SDL_GetWindowSizeInPixels(win, &w, &h);
    return static_cast<uint32_t>(h > 0 ? h : 0);
  }

private:
  SDL_Window *win;
  bool quit = false;
};

} // namespace

std::vector<const char *> getRequiredInstanceExtensions() {
  Uint32 count = 0;
  const char *const *extensions = SDL_Vulkan_GetInstanceExtensions(&count);
  if (!extensions)
    return {};
  return std::vector<const char *>(extensions, extensions + count);
}

Expected<std::unique_ptr<Window>> create(const Options &options) {
  if (!SDL_WasInit(SDL_INIT_VIDEO) && !SDL_InitSubSystem(SDL_INIT_VIDEO))
    return makeError(std::string("shaderlab: SDL_Init failed: ") +
                     SDL_GetError());

  Uint32 flags = SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE;
  SDL_Window *sdlWin =
      SDL_CreateWindow(options.title.c_str(), static_cast<int>(options.width),
                       static_cast<int>(options.height), flags);
  if (!sdlWin)
    return makeError(std::string("shaderlab: SDL_CreateWindow failed: ") +
                     SDL_GetError());

  if (options.fullscreen && !SDL_SetWindowFullscreen(sdlWin, true))
    return makeError(
        std::string("shaderlab: SDL_SetWindowFullscreen failed: ") +
        SDL_GetError());

  return std::unique_ptr<Window>(new SDLWindow(sdlWin));
}

} // namespace shaderlab::window
