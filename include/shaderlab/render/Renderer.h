//===- Renderer.h ---------------------------------------------------------===//
//
// Vulkan renderer for shaderlab.
//
// shaderlab owns everything from shader source compilation to pixels on the
// screen, with Vulkan as its sole rendering backend. The renderer maintains
// the Vulkan instance, device, swapchain, pipeline, command buffers, and
// synchronization, and presents the result in a window.
//
//===----------------------------------------------------------------------===//
#ifndef SHADERLAB_RENDER_RENDERER_H
#define SHADERLAB_RENDER_RENDERER_H

#include "shaderlab/Support/Error.h"
#include "shaderlab/compile/Compile.h"
#include "shaderlab/interface/Interface.h"
#include "shaderlab/runtime/Runtime.h"
#include "shaderlab/window/Window.h"

#include <vulkan/vulkan.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace shaderlab::render {

struct Options {
  window::Options window;
  compile::CompiledProgram program;
  interface::ProgramInterface interface;
};

/// Invoked once per frame when set. Returns an Error only when the renderer
/// can no longer present (a failed pipeline swap); ordinary reload failures
/// are reported by the hook itself and keep the last-good program running.
using ReloadHook = std::function<Error()>;

class Renderer {
public:
  ~Renderer();

  Renderer(const Renderer &) = delete;
  Renderer &operator=(const Renderer &) = delete;

  /// Creates the window, Vulkan instance/device/swapchain, and pipeline.
  static Expected<std::unique_ptr<Renderer>> create(Options options);

  /// Runs the render loop until the window is closed. When a reload hook is
  /// set it is invoked once per iteration.
  Error run();

  /// Installs \p Hook to be invoked each frame of the render loop.
  void setReloadHook(ReloadHook hook);

  /// Replaces the compiled program. When \p Interface differs from the current
  /// one the descriptor layout and resources are rebuilt as well; otherwise
  /// only the pipeline is swapped.
  Error setProgram(compile::CompiledProgram program,
                   interface::ProgramInterface interface);

private:
  Renderer();

  Error createInstance();
  Error createSurface();
  Error pickPhysicalDevice();
  Error createDevice();
  Error createSwapchain();
  Error createRenderPass();
  Error createFramebuffers();
  Error createDescriptorSetLayout();
  Error createPipeline();
  Error createResources();
  Error createSyncObjects();

  VkSurfaceFormatKHR chooseSurfaceFormat();
  VkPresentModeKHR choosePresentMode();
  VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR &capabilities);
  Expected<VkShaderModule>
  createShaderModule(const std::vector<uint32_t> &spirv);
  Error createBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
                     VkMemoryPropertyFlags properties, VkBuffer &buffer,
                     VkDeviceMemory &memory, void **mapped);

  Error recordFrame(uint32_t index, uint32_t imageIndex);
  Error drawFrame();
  Error recreateSwapchain();

  void destroySwapchain();
  void destroyResources();
  void destroySyncObjects();
  void destroyPipeline();
  void destroyDescriptorSetLayout();
  void destroyRenderPass();
  void destroyDevice();
  void destroyInstance();

  static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
      VkDebugUtilsMessageSeverityFlagBitsEXT severity,
      VkDebugUtilsMessageTypeFlagsEXT type,
      const VkDebugUtilsMessengerCallbackDataEXT *data, void *userData);

  struct FrameData {
    VkBuffer environmentBuffer = VK_NULL_HANDLE;
    VkDeviceMemory environmentMemory = VK_NULL_HANDLE;
    void *environmentPtr = nullptr;
    VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    VkFence inFlight = VK_NULL_HANDLE;
  };

  Options options;

  ReloadHook reloadHook;

  std::unique_ptr<window::Window> win;
  runtime::Clock clock;
  uint32_t frameIndex = 0;

  VkInstance instance = VK_NULL_HANDLE;
  VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
  VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
  uint32_t graphicsFamily = 0;
  uint32_t presentFamily = 0;
  VkDevice device = VK_NULL_HANDLE;
  VkQueue graphicsQueue = VK_NULL_HANDLE;
  VkQueue presentQueue = VK_NULL_HANDLE;

  VkSurfaceKHR surface = VK_NULL_HANDLE;

  VkSwapchainKHR swapchain = VK_NULL_HANDLE;
  VkFormat swapchainFormat = VK_FORMAT_UNDEFINED;
  VkExtent2D swapchainExtent{};
  std::vector<VkImage> swapchainImages;
  std::vector<VkImageView> swapchainImageViews;
  std::vector<VkFramebuffer> swapchainFramebuffers;

  VkRenderPass renderPass = VK_NULL_HANDLE;
  VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
  VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
  VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
  VkPipeline pipeline = VK_NULL_HANDLE;

  VkBuffer quadVertexBuffer = VK_NULL_HANDLE;
  VkDeviceMemory quadVertexMemory = VK_NULL_HANDLE;

  static constexpr uint32_t kMaxFramesInFlight = 2;
  FrameData frames[kMaxFramesInFlight];
  uint32_t currentFrame = 0;
  std::vector<VkFence> imageInFlight;

  // One acquire semaphore per swapchain image, rotated in lockstep with the
  // FIFO acquisition order. Reusing a frame-level acquire semaphore for a
  // different image while a previous presentation is still in flight would
  // race with the swapchain. The render-finished semaphores are likewise
  // per image, selected by the acquired image index.
  std::vector<VkSemaphore> acquireSemaphores;
  std::vector<VkSemaphore> renderFinishedSemaphores;
  uint32_t acquireRotate = 0;
};

} // namespace shaderlab::render

#endif // SHADERLAB_RENDER_RENDERER_H
