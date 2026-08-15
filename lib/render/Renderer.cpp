//===- Renderer.cpp -------------------------------------------------------===//
//
// Vulkan renderer implementation.
//
//===----------------------------------------------------------------------===//
#include "shaderlab/render/Renderer.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>
#include <thread>

namespace shaderlab::render {
namespace {

constexpr const char *kValidationLayer = "VK_LAYER_KHRONOS_validation";
constexpr const char *kDebugUtilsExtension = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;

std::string vkResultToString(VkResult result) {
  switch (result) {
  case VK_SUCCESS:
    return "VK_SUCCESS";
  case VK_ERROR_OUT_OF_DATE_KHR:
    return "VK_ERROR_OUT_OF_DATE_KHR";
  case VK_SUBOPTIMAL_KHR:
    return "VK_SUBOPTIMAL_KHR";
  case VK_ERROR_INITIALIZATION_FAILED:
    return "VK_ERROR_INITIALIZATION_FAILED";
  case VK_ERROR_DEVICE_LOST:
    return "VK_ERROR_DEVICE_LOST";
  case VK_ERROR_SURFACE_LOST_KHR:
    return "VK_ERROR_SURFACE_LOST_KHR";
  case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR:
    return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
  case VK_ERROR_EXTENSION_NOT_PRESENT:
    return "VK_ERROR_EXTENSION_NOT_PRESENT";
  default:
    return "VkResult(" + std::to_string(static_cast<int>(result)) + ")";
  }
}

Error checkVk(VkResult result, const char *context) {
  if (result == VK_SUCCESS)
    return Error::success();
  return makeError(std::string("shaderlab: ") + context + ": " +
                   vkResultToString(result));
}

bool hasValidationLayer() {
  uint32_t count = 0;
  vkEnumerateInstanceLayerProperties(&count, nullptr);
  std::vector<VkLayerProperties> layers(count);
  vkEnumerateInstanceLayerProperties(&count, layers.data());
  for (const VkLayerProperties &layer : layers)
    if (std::strcmp(layer.layerName, kValidationLayer) == 0)
      return true;
  return false;
}

VkResult createDebugUtilsMessengerEXT(
    VkInstance instance, const VkDebugUtilsMessengerCreateInfoEXT *createInfo,
    VkDebugUtilsMessengerEXT *messenger) {
  auto func = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
      vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
  if (!func)
    return VK_ERROR_EXTENSION_NOT_PRESENT;
  return func(instance, createInfo, nullptr, messenger);
}

void destroyDebugUtilsMessengerEXT(VkInstance instance,
                                   VkDebugUtilsMessengerEXT messenger) {
  auto func = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
      vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
  if (func)
    func(instance, messenger, nullptr);
}

struct QueueFamilyIndices {
  uint32_t graphics = 0;
  uint32_t present = 0;
};

} // namespace

Renderer::Renderer() = default;

Renderer::~Renderer() {
  if (device)
    vkDeviceWaitIdle(device);
  destroySyncObjects();
  destroyResources();
  destroyPipeline();
  destroyDescriptorSetLayout();
  destroySwapchain();
  destroyRenderPass();
  if (surface && instance)
    vkDestroySurfaceKHR(instance, surface, nullptr);
  surface = VK_NULL_HANDLE;
  destroyDevice();
  destroyInstance();
}

VKAPI_ATTR VkBool32 VKAPI_CALL Renderer::debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT type,
    const VkDebugUtilsMessengerCallbackDataEXT *data, void *userData) {
  (void)severity;
  (void)type;
  (void)userData;
  std::cerr << "shaderlab: validation: "
            << (data && data->pMessage ? data->pMessage : "(no message)")
            << "\n";
  return VK_FALSE;
}

Expected<std::unique_ptr<Renderer>> Renderer::create(Options options) {
  std::unique_ptr<Renderer> r(new Renderer());
  r->options = std::move(options);

  Error err;
  Expected<std::unique_ptr<window::Window>> win =
      window::create(r->options.window);
  if (!win)
    return win.takeError();
  r->win = std::move(*win);

  err = r->createInstance();
  if (err)
    return err;
  err = r->createSurface();
  if (err)
    return err;
  err = r->pickPhysicalDevice();
  if (err)
    return err;
  err = r->createDevice();
  if (err)
    return err;
  err = r->createSwapchain();
  if (err)
    return err;
  err = r->createRenderPass();
  if (err)
    return err;
  err = r->createFramebuffers();
  if (err)
    return err;
  err = r->createDescriptorSetLayout();
  if (err)
    return err;
  err = r->createPipeline();
  if (err)
    return err;
  err = r->createResources();
  if (err)
    return err;
  err = r->createSyncObjects();
  if (err)
    return err;

  return r;
}

void Renderer::setReloadHook(ReloadHook hook) {
  reloadHook = std::move(hook);
}

Error Renderer::setProgram(compile::CompiledProgram program,
                           interface::ProgramInterface interface) {
  Error err = checkVk(vkDeviceWaitIdle(device), "vkDeviceWaitIdle");
  if (err)
    return err;

  bool interfaceChanged =
      interface.vertexStrideBytes != options.interface.vertexStrideBytes ||
      interface.environment.set != options.interface.environment.set ||
      interface.environment.binding != options.interface.environment.binding ||
      interface.environment.sizeBytes !=
          options.interface.environment.sizeBytes ||
      interface.vertexAttributes != options.interface.vertexAttributes;

  destroyPipeline();
  if (interfaceChanged) {
    destroyResources();
    destroyDescriptorSetLayout();
    options.interface = std::move(interface);
    err = createDescriptorSetLayout();
    if (err)
      return err;
    err = createResources();
    if (err)
      return err;
  }
  options.program = std::move(program);
  return createPipeline();
}

Error Renderer::run() {
  while (!win->shouldClose()) {
    win->pollEvents();

    if (reloadHook) {
      Error reloadError = reloadHook();
      if (reloadError) {
        std::cerr << "shaderlab: reload failed: " << reloadError.errorMessage()
                  << "\n";
        return reloadError;
      }
    }

    uint32_t width = win->getWidth();
    uint32_t height = win->getHeight();
    if (width == 0 || height == 0) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      continue;
    }
    if (width != swapchainExtent.width || height != swapchainExtent.height) {
      Error err = recreateSwapchain();
      if (err)
        return err;
      continue;
    }

    Error err = drawFrame();
    if (err)
      return err;
  }
  vkDeviceWaitIdle(device);
  return Error::success();
}

Error Renderer::createInstance() {
  std::vector<const char *> extensions =
      window::getRequiredInstanceExtensions();
  std::vector<const char *> layers;

  VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
  bool debugUtils = hasValidationLayer();
  if (debugUtils) {
    extensions.push_back(kDebugUtilsExtension);
    layers.push_back(kValidationLayer);
    debugCreateInfo.sType =
        VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    debugCreateInfo.messageSeverity =
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    debugCreateInfo.messageType =
        VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    debugCreateInfo.pfnUserCallback = &Renderer::debugCallback;
    debugCreateInfo.pUserData = this;
  }

  VkApplicationInfo appInfo{};
  appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  appInfo.pApplicationName = "shaderlab";
  appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
  appInfo.pEngineName = "shaderlab";
  appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
  appInfo.apiVersion = VK_API_VERSION_1_3;

  VkInstanceCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  ci.pApplicationInfo = &appInfo;
  ci.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
  ci.ppEnabledExtensionNames = extensions.data();
  ci.enabledLayerCount = static_cast<uint32_t>(layers.size());
  ci.ppEnabledLayerNames = layers.data();
  if (debugUtils)
    ci.pNext = &debugCreateInfo;

  Error err =
      checkVk(vkCreateInstance(&ci, nullptr, &instance), "vkCreateInstance");
  if (err)
    return err;
  if (debugUtils)
    createDebugUtilsMessengerEXT(instance, &debugCreateInfo, &debugMessenger);
  return Error::success();
}

Error Renderer::createSurface() {
  surface = win->createSurface(instance);
  if (surface == VK_NULL_HANDLE)
    return makeError("shaderlab: failed to create the Vulkan surface");
  return Error::success();
}

Error Renderer::pickPhysicalDevice() {
  uint32_t count = 0;
  vkEnumeratePhysicalDevices(instance, &count, nullptr);
  if (count == 0)
    return makeError("shaderlab: no Vulkan-capable GPU found");
  std::vector<VkPhysicalDevice> devices(count);
  vkEnumeratePhysicalDevices(instance, &count, devices.data());

  VkPhysicalDevice best = VK_NULL_HANDLE;
  uint32_t bestScore = 0;
  QueueFamilyIndices bestIndices;

  for (VkPhysicalDevice candidate : devices) {
    uint32_t extensionCount = 0;
    vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount,
                                         nullptr);
    std::vector<VkExtensionProperties> extensions(extensionCount);
    vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount,
                                         extensions.data());
    bool hasSwapchain = false;
    for (const VkExtensionProperties &extension : extensions)
      if (std::strcmp(extension.extensionName,
                      VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0)
        hasSwapchain = true;
    if (!hasSwapchain)
      continue;

    uint32_t familyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
    std::vector<VkQueueFamilyProperties> families(familyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount,
                                             families.data());
    QueueFamilyIndices indices;
    bool hasGraphics = false;
    bool hasPresent = false;
    for (uint32_t i = 0; i < familyCount; ++i) {
      VkBool32 present = VK_FALSE;
      vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface, &present);
      if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
        indices.graphics = i;
        hasGraphics = true;
      }
      if (present == VK_TRUE) {
        indices.present = i;
        hasPresent = true;
      }
    }
    if (!hasGraphics || !hasPresent)
      continue;

    VkSurfaceCapabilitiesKHR capabilities;
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(candidate, surface,
                                                  &capabilities) != VK_SUCCESS)
      continue;
    uint32_t formatCount = 0;
    uint32_t modeCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(candidate, surface, &formatCount,
                                         nullptr);
    vkGetPhysicalDeviceSurfacePresentModesKHR(candidate, surface, &modeCount,
                                              nullptr);
    if (formatCount == 0 || modeCount == 0)
      continue;

    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(candidate, &properties);
    uint32_t score =
        properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 1000u
                                                                      : 1u;
    if (score > bestScore) {
      bestScore = score;
      best = candidate;
      bestIndices = indices;
    }
  }

  if (best == VK_NULL_HANDLE)
    return makeError("shaderlab: no suitable Vulkan device found (requires "
                     "graphics and present queues plus swapchain support)");
  physicalDevice = best;
  graphicsFamily = bestIndices.graphics;
  presentFamily = bestIndices.present;
  return Error::success();
}

Error Renderer::createDevice() {
  VkPhysicalDeviceFeatures features{};
  float priority = 1.0f;
  std::array<VkDeviceQueueCreateInfo, 2> queueInfos{};
  uint32_t queueCount = 1;
  queueInfos[0].sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
  queueInfos[0].queueFamilyIndex = graphicsFamily;
  queueInfos[0].queueCount = 1;
  queueInfos[0].pQueuePriorities = &priority;
  if (presentFamily != graphicsFamily) {
    queueInfos[1] = queueInfos[0];
    queueInfos[1].queueFamilyIndex = presentFamily;
    ++queueCount;
  }

  const char *deviceExtensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
  VkDeviceCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
  ci.queueCreateInfoCount = queueCount;
  ci.pQueueCreateInfos = queueInfos.data();
  ci.pEnabledFeatures = &features;
  ci.enabledExtensionCount = 1;
  ci.ppEnabledExtensionNames = deviceExtensions;

  Error err = checkVk(vkCreateDevice(physicalDevice, &ci, nullptr, &device),
                      "vkCreateDevice");
  if (err)
    return err;
  vkGetDeviceQueue(device, graphicsFamily, 0, &graphicsQueue);
  vkGetDeviceQueue(device, presentFamily, 0, &presentQueue);
  return Error::success();
}

VkSurfaceFormatKHR Renderer::chooseSurfaceFormat() {
  uint32_t count = 0;
  vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &count,
                                       nullptr);
  std::vector<VkSurfaceFormatKHR> formats(count);
  vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &count,
                                       formats.data());
  for (const VkSurfaceFormatKHR &format : formats)
    if (format.format == VK_FORMAT_B8G8R8A8_SRGB &&
        format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
      return format;
  return formats.empty() ? VkSurfaceFormatKHR{} : formats[0];
}

VkPresentModeKHR Renderer::choosePresentMode() {
  uint32_t count = 0;
  vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &count,
                                            nullptr);
  std::vector<VkPresentModeKHR> modes(count);
  vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &count,
                                            modes.data());
  for (VkPresentModeKHR mode : modes)
    if (mode == VK_PRESENT_MODE_MAILBOX_KHR)
      return mode;
  return VK_PRESENT_MODE_FIFO_KHR;
}

VkExtent2D Renderer::chooseSwapExtent(const VkSurfaceCapabilitiesKHR &caps) {
  if (caps.currentExtent.width != std::numeric_limits<uint32_t>::max())
    return caps.currentExtent;
  VkExtent2D extent{win->getWidth(), win->getHeight()};
  extent.width = std::clamp(extent.width, caps.minImageExtent.width,
                            caps.maxImageExtent.width);
  extent.height = std::clamp(extent.height, caps.minImageExtent.height,
                             caps.maxImageExtent.height);
  return extent;
}

Error Renderer::createSwapchain() {
  VkSurfaceCapabilitiesKHR capabilities;
  VkResult result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
      physicalDevice, surface, &capabilities);
  if (result != VK_SUCCESS)
    return makeError("shaderlab: vkGetPhysicalDeviceSurfaceCapabilitiesKHR: " +
                     vkResultToString(result));

  VkSurfaceFormatKHR format = chooseSurfaceFormat();
  VkPresentModeKHR presentMode = choosePresentMode();
  VkExtent2D extent = chooseSwapExtent(capabilities);

  uint32_t imageCount = capabilities.minImageCount + 1;
  if (capabilities.maxImageCount > 0 && imageCount > capabilities.maxImageCount)
    imageCount = capabilities.maxImageCount;

  VkSwapchainCreateInfoKHR ci{};
  ci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
  ci.surface = surface;
  ci.minImageCount = imageCount;
  ci.imageFormat = format.format;
  ci.imageColorSpace = format.colorSpace;
  ci.imageExtent = extent;
  ci.imageArrayLayers = 1;
  ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

  std::array<uint32_t, 2> queueFamilyIndices = {graphicsFamily, presentFamily};
  if (graphicsFamily != presentFamily) {
    ci.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
    ci.queueFamilyIndexCount = 2;
    ci.pQueueFamilyIndices = queueFamilyIndices.data();
  } else {
    ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ci.queueFamilyIndexCount = 0;
    ci.pQueueFamilyIndices = nullptr;
  }

  ci.preTransform = capabilities.currentTransform;
  ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
  ci.presentMode = presentMode;
  ci.clipped = VK_TRUE;
  ci.oldSwapchain = VK_NULL_HANDLE;

  result = vkCreateSwapchainKHR(device, &ci, nullptr, &swapchain);
  if (result != VK_SUCCESS)
    return makeError("shaderlab: vkCreateSwapchainKHR: " +
                     vkResultToString(result));

  swapchainFormat = format.format;
  swapchainExtent = extent;

  uint32_t count = 0;
  vkGetSwapchainImagesKHR(device, swapchain, &count, nullptr);
  swapchainImages.resize(count);
  vkGetSwapchainImagesKHR(device, swapchain, &count, swapchainImages.data());

  swapchainImageViews.resize(count);
  for (uint32_t i = 0; i < count; ++i) {
    VkImageViewCreateInfo viewCi{};
    viewCi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewCi.image = swapchainImages[i];
    viewCi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewCi.format = swapchainFormat;
    viewCi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewCi.subresourceRange.baseMipLevel = 0;
    viewCi.subresourceRange.levelCount = 1;
    viewCi.subresourceRange.baseArrayLayer = 0;
    viewCi.subresourceRange.layerCount = 1;
    result =
        vkCreateImageView(device, &viewCi, nullptr, &swapchainImageViews[i]);
    if (result != VK_SUCCESS)
      return makeError("shaderlab: vkCreateImageView: " +
                       vkResultToString(result));
  }
  return Error::success();
}

Error Renderer::createRenderPass() {
  VkAttachmentDescription color{};
  color.format = swapchainFormat;
  color.samples = VK_SAMPLE_COUNT_1_BIT;
  color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
  color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
  color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
  color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  color.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

  VkAttachmentReference colorRef{};
  colorRef.attachment = 0;
  colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

  VkSubpassDescription subpass{};
  subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
  subpass.colorAttachmentCount = 1;
  subpass.pColorAttachments = &colorRef;

  VkSubpassDependency dependency{};
  dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
  dependency.dstSubpass = 0;
  dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  dependency.srcAccessMask = 0;
  dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

  VkRenderPassCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
  ci.attachmentCount = 1;
  ci.pAttachments = &color;
  ci.subpassCount = 1;
  ci.pSubpasses = &subpass;
  ci.dependencyCount = 1;
  ci.pDependencies = &dependency;

  return checkVk(vkCreateRenderPass(device, &ci, nullptr, &renderPass),
                 "vkCreateRenderPass");
}

Error Renderer::createFramebuffers() {
  swapchainFramebuffers.resize(swapchainImageViews.size());
  for (size_t i = 0; i < swapchainImageViews.size(); ++i) {
    VkImageView attachments[] = {swapchainImageViews[i]};
    VkFramebufferCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    ci.renderPass = renderPass;
    ci.attachmentCount = 1;
    ci.pAttachments = attachments;
    ci.width = swapchainExtent.width;
    ci.height = swapchainExtent.height;
    ci.layers = 1;
    VkResult result =
        vkCreateFramebuffer(device, &ci, nullptr, &swapchainFramebuffers[i]);
    if (result != VK_SUCCESS)
      return makeError("shaderlab: vkCreateFramebuffer: " +
                       vkResultToString(result));
  }
  return Error::success();
}

Error Renderer::createDescriptorSetLayout() {
  VkDescriptorSetLayoutBinding binding{};
  binding.binding = options.interface.environment.binding;
  binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
  binding.descriptorCount = 1;
  binding.stageFlags =
      VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
  binding.pImmutableSamplers = nullptr;

  VkDescriptorSetLayoutCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
  ci.bindingCount = 1;
  ci.pBindings = &binding;

  return checkVk(
      vkCreateDescriptorSetLayout(device, &ci, nullptr, &descriptorSetLayout),
      "vkCreateDescriptorSetLayout");
}

Expected<VkShaderModule>
Renderer::createShaderModule(const std::vector<uint32_t> &spirv) {
  VkShaderModuleCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
  ci.codeSize = spirv.size() * sizeof(uint32_t);
  ci.pCode = spirv.data();

  VkShaderModule module = VK_NULL_HANDLE;
  VkResult result = vkCreateShaderModule(device, &ci, nullptr, &module);
  if (result != VK_SUCCESS)
    return makeError("shaderlab: vkCreateShaderModule: " +
                     vkResultToString(result));
  return module;
}

Error Renderer::createPipeline() {
  Expected<VkShaderModule> vertexModule =
      createShaderModule(options.program.vertex.spirv);
  if (!vertexModule)
    return vertexModule.takeError();
  Expected<VkShaderModule> fragmentModule =
      createShaderModule(options.program.fragment.spirv);
  if (!fragmentModule)
    return fragmentModule.takeError();

  std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
  stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
  stages[0].module = *vertexModule;
  stages[0].pName = "main";
  stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
  stages[1].module = *fragmentModule;
  stages[1].pName = "main";

  VkPipelineLayoutCreateInfo layoutCi{};
  layoutCi.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
  layoutCi.setLayoutCount = 1;
  layoutCi.pSetLayouts = &descriptorSetLayout;
  VkResult result =
      vkCreatePipelineLayout(device, &layoutCi, nullptr, &pipelineLayout);
  if (result != VK_SUCCESS)
    return makeError("shaderlab: vkCreatePipelineLayout: " +
                     vkResultToString(result));

  VkVertexInputBindingDescription binding{};
  binding.binding = 0;
  binding.stride = options.interface.vertexStrideBytes;
  binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

  std::vector<VkVertexInputAttributeDescription> attributes;
  for (const interface::VertexAttribute &attribute :
       options.interface.vertexAttributes) {
    VkVertexInputAttributeDescription attributeDesc{};
    attributeDesc.location = attribute.location;
    attributeDesc.binding = 0;
    attributeDesc.format = VK_FORMAT_R32G32_SFLOAT;
    attributeDesc.offset = attribute.offsetBytes;
    attributes.push_back(attributeDesc);
  }

  VkPipelineVertexInputStateCreateInfo vertexInput{};
  vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
  vertexInput.vertexBindingDescriptionCount = 1;
  vertexInput.pVertexBindingDescriptions = &binding;
  vertexInput.vertexAttributeDescriptionCount =
      static_cast<uint32_t>(attributes.size());
  vertexInput.pVertexAttributeDescriptions = attributes.data();

  VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
  inputAssembly.sType =
      VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
  inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  inputAssembly.primitiveRestartEnable = VK_FALSE;

  VkPipelineViewportStateCreateInfo viewportState{};
  viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
  viewportState.viewportCount = 1;
  viewportState.scissorCount = 1;

  VkPipelineRasterizationStateCreateInfo rasterizer{};
  rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
  rasterizer.depthClampEnable = VK_FALSE;
  rasterizer.rasterizerDiscardEnable = VK_FALSE;
  rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
  rasterizer.lineWidth = 1.0f;
  rasterizer.cullMode = VK_CULL_MODE_NONE;
  rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
  rasterizer.depthBiasEnable = VK_FALSE;

  VkPipelineMultisampleStateCreateInfo multisample{};
  multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
  multisample.sampleShadingEnable = VK_FALSE;
  multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

  VkPipelineColorBlendAttachmentState blendAttachment{};
  blendAttachment.colorWriteMask =
      VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
      VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
  blendAttachment.blendEnable = VK_FALSE;

  VkPipelineColorBlendStateCreateInfo colorBlend{};
  colorBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
  colorBlend.logicOpEnable = VK_FALSE;
  colorBlend.attachmentCount = 1;
  colorBlend.pAttachments = &blendAttachment;

  std::array<VkDynamicState, 2> dynamicStates = {VK_DYNAMIC_STATE_VIEWPORT,
                                                 VK_DYNAMIC_STATE_SCISSOR};
  VkPipelineDynamicStateCreateInfo dynamicState{};
  dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
  dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
  dynamicState.pDynamicStates = dynamicStates.data();

  VkGraphicsPipelineCreateInfo pipelineCi{};
  pipelineCi.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
  pipelineCi.stageCount = 2;
  pipelineCi.pStages = stages.data();
  pipelineCi.pVertexInputState = &vertexInput;
  pipelineCi.pInputAssemblyState = &inputAssembly;
  pipelineCi.pViewportState = &viewportState;
  pipelineCi.pRasterizationState = &rasterizer;
  pipelineCi.pMultisampleState = &multisample;
  pipelineCi.pDepthStencilState = nullptr;
  pipelineCi.pColorBlendState = &colorBlend;
  pipelineCi.pDynamicState = &dynamicState;
  pipelineCi.layout = pipelineLayout;
  pipelineCi.renderPass = renderPass;
  pipelineCi.subpass = 0;

  result = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineCi,
                                     nullptr, &pipeline);
  if (result != VK_SUCCESS)
    return makeError("shaderlab: vkCreateGraphicsPipelines: " +
                     vkResultToString(result));

  vkDestroyShaderModule(device, *fragmentModule, nullptr);
  vkDestroyShaderModule(device, *vertexModule, nullptr);
  return Error::success();
}

Error Renderer::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
                             VkMemoryPropertyFlags properties, VkBuffer &buffer,
                             VkDeviceMemory &memory, void **mapped) {
  VkBufferCreateInfo bufferCi{};
  bufferCi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
  bufferCi.size = size;
  bufferCi.usage = usage;
  bufferCi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  Error err = checkVk(vkCreateBuffer(device, &bufferCi, nullptr, &buffer),
                      "vkCreateBuffer");
  if (err)
    return err;

  VkMemoryRequirements memoryRequirements;
  vkGetBufferMemoryRequirements(device, buffer, &memoryRequirements);
  VkPhysicalDeviceMemoryProperties memoryProperties;
  vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memoryProperties);

  uint32_t typeIndex = 0;
  bool found = false;
  for (uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i) {
    if ((memoryRequirements.memoryTypeBits & (1u << i)) &&
        (memoryProperties.memoryTypes[i].propertyFlags & properties) ==
            properties) {
      typeIndex = i;
      found = true;
      break;
    }
  }
  if (!found)
    return makeError("shaderlab: no suitable memory type for buffer");

  VkMemoryAllocateInfo allocInfo{};
  allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
  allocInfo.allocationSize = memoryRequirements.size;
  allocInfo.memoryTypeIndex = typeIndex;
  err = checkVk(vkAllocateMemory(device, &allocInfo, nullptr, &memory),
                "vkAllocateMemory");
  if (err)
    return err;
  err = checkVk(vkBindBufferMemory(device, buffer, memory, 0),
                "vkBindBufferMemory");
  if (err)
    return err;

  if (mapped) {
    err =
        checkVk(vkMapMemory(device, memory, 0, size, 0, mapped), "vkMapMemory");
    if (err)
      return err;
  }
  return Error::success();
}

Error Renderer::createResources() {
  struct QuadVertex {
    float x;
    float y;
    float u;
    float v;
  };
  constexpr std::array<QuadVertex, 6> quad = {{
      {-1.0f, -1.0f, 0.0f, 1.0f},
      {1.0f, -1.0f, 1.0f, 1.0f},
      {1.0f, 1.0f, 1.0f, 0.0f},
      {-1.0f, -1.0f, 0.0f, 1.0f},
      {1.0f, 1.0f, 1.0f, 0.0f},
      {-1.0f, 1.0f, 0.0f, 0.0f},
  }};

  Error err = createBuffer(sizeof(quad), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                           quadVertexBuffer, quadVertexMemory, nullptr);
  if (err)
    return err;

  void *data = nullptr;
  vkMapMemory(device, quadVertexMemory, 0, sizeof(quad), 0, &data);
  std::memcpy(data, quad.data(), sizeof(quad));
  vkUnmapMemory(device, quadVertexMemory);

  VkDescriptorPoolSize poolSize{};
  poolSize.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
  poolSize.descriptorCount = kMaxFramesInFlight;
  VkDescriptorPoolCreateInfo poolCi{};
  poolCi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
  poolCi.maxSets = kMaxFramesInFlight;
  poolCi.poolSizeCount = 1;
  poolCi.pPoolSizes = &poolSize;
  err =
      checkVk(vkCreateDescriptorPool(device, &poolCi, nullptr, &descriptorPool),
              "vkCreateDescriptorPool");
  if (err)
    return err;

  for (uint32_t f = 0; f < kMaxFramesInFlight; ++f) {
    FrameData &frame = frames[f];
    err = createBuffer(options.interface.environment.sizeBytes,
                       VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                       VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                           VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                       frame.environmentBuffer, frame.environmentMemory,
                       &frame.environmentPtr);
    if (err)
      return err;

    VkDescriptorSetAllocateInfo allocCi{};
    allocCi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocCi.descriptorPool = descriptorPool;
    allocCi.descriptorSetCount = 1;
    allocCi.pSetLayouts = &descriptorSetLayout;
    err = checkVk(
        vkAllocateDescriptorSets(device, &allocCi, &frame.descriptorSet),
        "vkAllocateDescriptorSets");
    if (err)
      return err;

    VkDescriptorBufferInfo bufferInfo{};
    bufferInfo.buffer = frame.environmentBuffer;
    bufferInfo.offset = 0;
    bufferInfo.range = options.interface.environment.sizeBytes;

    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = frame.descriptorSet;
    write.dstBinding = options.interface.environment.binding;
    write.dstArrayElement = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    write.pBufferInfo = &bufferInfo;
    vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);

    VkCommandPoolCreateInfo commandPoolCi{};
    commandPoolCi.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    commandPoolCi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    commandPoolCi.queueFamilyIndex = graphicsFamily;
    err = checkVk(vkCreateCommandPool(device, &commandPoolCi, nullptr,
                                      &frame.commandPool),
                  "vkCreateCommandPool");
    if (err)
      return err;

    VkCommandBufferAllocateInfo bufferAllocCi{};
    bufferAllocCi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    bufferAllocCi.commandPool = frame.commandPool;
    bufferAllocCi.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    bufferAllocCi.commandBufferCount = 1;
    err = checkVk(
        vkAllocateCommandBuffers(device, &bufferAllocCi, &frame.commandBuffer),
        "vkAllocateCommandBuffers");
    if (err)
      return err;
  }
  return Error::success();
}

Error Renderer::createSyncObjects() {
  imageInFlight.assign(swapchainImages.size(), VK_NULL_HANDLE);

  VkSemaphoreCreateInfo semaphoreCi{};
  semaphoreCi.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

  acquireSemaphores.resize(swapchainImages.size(), VK_NULL_HANDLE);
  renderFinishedSemaphores.resize(swapchainImages.size(), VK_NULL_HANDLE);
  for (size_t i = 0; i < swapchainImages.size(); ++i) {
    Error err = checkVk(
        vkCreateSemaphore(device, &semaphoreCi, nullptr, &acquireSemaphores[i]),
        "vkCreateSemaphore");
    if (err)
      return err;
    err = checkVk(vkCreateSemaphore(device, &semaphoreCi, nullptr,
                                    &renderFinishedSemaphores[i]),
                  "vkCreateSemaphore");
    if (err)
      return err;
  }

  VkFenceCreateInfo fenceCi{};
  fenceCi.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
  fenceCi.flags = VK_FENCE_CREATE_SIGNALED_BIT;

  for (uint32_t f = 0; f < kMaxFramesInFlight; ++f) {
    FrameData &frame = frames[f];
    Error err =
        checkVk(vkCreateFence(device, &fenceCi, nullptr, &frame.inFlight),
                "vkCreateFence");
    if (err)
      return err;
  }
  return Error::success();
}

Error Renderer::recordFrame(uint32_t index, uint32_t imageIndex) {
  FrameData &frame = frames[index];

  VkCommandBufferBeginInfo beginInfo{};
  beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  beginInfo.flags = 0;
  Error err = checkVk(vkBeginCommandBuffer(frame.commandBuffer, &beginInfo),
                      "vkBeginCommandBuffer");
  if (err)
    return err;

  VkClearValue clear{};
  clear.color = {{0.02f, 0.02f, 0.03f, 1.0f}};

  VkRenderPassBeginInfo renderPassBegin{};
  renderPassBegin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
  renderPassBegin.renderPass = renderPass;
  renderPassBegin.framebuffer = swapchainFramebuffers[imageIndex];
  renderPassBegin.renderArea.offset = {0, 0};
  renderPassBegin.renderArea.extent = swapchainExtent;
  renderPassBegin.clearValueCount = 1;
  renderPassBegin.pClearValues = &clear;

  vkCmdBeginRenderPass(frame.commandBuffer, &renderPassBegin,
                       VK_SUBPASS_CONTENTS_INLINE);
  vkCmdBindPipeline(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                    pipeline);

  VkDeviceSize offset = 0;
  vkCmdBindVertexBuffers(frame.commandBuffer, 0, 1, &quadVertexBuffer, &offset);
  vkCmdBindDescriptorSets(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          pipelineLayout, 0, 1, &frame.descriptorSet, 0,
                          nullptr);

  VkViewport viewport{};
  viewport.x = 0.0f;
  viewport.y = 0.0f;
  viewport.width = static_cast<float>(swapchainExtent.width);
  viewport.height = static_cast<float>(swapchainExtent.height);
  viewport.minDepth = 0.0f;
  viewport.maxDepth = 1.0f;
  vkCmdSetViewport(frame.commandBuffer, 0, 1, &viewport);

  VkRect2D scissor{};
  scissor.offset = {0, 0};
  scissor.extent = swapchainExtent;
  vkCmdSetScissor(frame.commandBuffer, 0, 1, &scissor);

  vkCmdDraw(frame.commandBuffer, 6, 1, 0, 0);
  vkCmdEndRenderPass(frame.commandBuffer);

  err = checkVk(vkEndCommandBuffer(frame.commandBuffer), "vkEndCommandBuffer");
  return err;
}

Error Renderer::drawFrame() {
  FrameData &frame = frames[currentFrame];

  Error err =
      checkVk(vkWaitForFences(device, 1, &frame.inFlight, VK_TRUE, UINT64_MAX),
              "vkWaitForFences");
  if (err)
    return err;

  uint32_t imageIndex = 0;
  VkSemaphore acquireSemaphore =
      acquireSemaphores[acquireRotate % acquireSemaphores.size()];
  VkResult result =
      vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, acquireSemaphore,
                            VK_NULL_HANDLE, &imageIndex);
  if (result == VK_ERROR_OUT_OF_DATE_KHR)
    return recreateSwapchain();
  if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
    return makeError("shaderlab: vkAcquireNextImageKHR: " +
                     vkResultToString(result));
  acquireRotate = (acquireRotate + 1) % acquireSemaphores.size();

  if (imageInFlight[imageIndex] != VK_NULL_HANDLE) {
    err = checkVk(vkWaitForFences(device, 1, &imageInFlight[imageIndex],
                                  VK_TRUE, UINT64_MAX),
                  "vkWaitForFences (image)");
    if (err)
      return err;
  }
  imageInFlight[imageIndex] = frame.inFlight;

  err = checkVk(vkResetFences(device, 1, &frame.inFlight), "vkResetFences");
  if (err)
    return err;

  runtime::EnvironmentData env = runtime::makeEnvironment(
      win->getWidth(), win->getHeight(), clock.elapsedSeconds(), frameIndex);
  std::memcpy(frame.environmentPtr, &env, sizeof(env));
  ++frameIndex;

  err = recordFrame(currentFrame, imageIndex);
  if (err)
    return err;

  VkPipelineStageFlags waitStage =
      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  VkSubmitInfo submit{};
  submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  submit.waitSemaphoreCount = 1;
  submit.pWaitSemaphores = &acquireSemaphore;
  submit.pWaitDstStageMask = &waitStage;
  submit.commandBufferCount = 1;
  submit.pCommandBuffers = &frame.commandBuffer;
  submit.signalSemaphoreCount = 1;
  submit.pSignalSemaphores = &renderFinishedSemaphores[imageIndex];
  err = checkVk(vkQueueSubmit(graphicsQueue, 1, &submit, frame.inFlight),
                "vkQueueSubmit");
  if (err)
    return err;

  VkPresentInfoKHR present{};
  present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
  present.waitSemaphoreCount = 1;
  present.pWaitSemaphores = &renderFinishedSemaphores[imageIndex];
  present.swapchainCount = 1;
  present.pSwapchains = &swapchain;
  present.pImageIndices = &imageIndex;
  result = vkQueuePresentKHR(presentQueue, &present);
  if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
    return recreateSwapchain();
  if (result != VK_SUCCESS)
    return makeError("shaderlab: vkQueuePresentKHR: " +
                     vkResultToString(result));

  currentFrame = (currentFrame + 1) % kMaxFramesInFlight;
  return Error::success();
}

Error Renderer::recreateSwapchain() {
  while (win->getWidth() == 0 || win->getHeight() == 0) {
    win->pollEvents();
    if (win->shouldClose())
      return Error::success();
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }

  Error err = checkVk(vkDeviceWaitIdle(device), "vkDeviceWaitIdle");
  if (err)
    return err;

  destroySwapchain();

  err = createSwapchain();
  if (err)
    return err;
  err = createFramebuffers();
  if (err)
    return err;

  // The number of swapchain images may have changed; re-create the
  // per-image semaphores. The device is idle here.
  for (VkSemaphore &semaphore : acquireSemaphores)
    vkDestroySemaphore(device, semaphore, nullptr);
  acquireSemaphores.clear();
  for (VkSemaphore &semaphore : renderFinishedSemaphores)
    vkDestroySemaphore(device, semaphore, nullptr);
  renderFinishedSemaphores.clear();
  VkSemaphoreCreateInfo semaphoreCi{};
  semaphoreCi.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
  acquireSemaphores.resize(swapchainImages.size(), VK_NULL_HANDLE);
  renderFinishedSemaphores.resize(swapchainImages.size(), VK_NULL_HANDLE);
  for (size_t i = 0; i < swapchainImages.size(); ++i) {
    err = checkVk(
        vkCreateSemaphore(device, &semaphoreCi, nullptr, &acquireSemaphores[i]),
        "vkCreateSemaphore");
    if (err)
      return err;
    err = checkVk(vkCreateSemaphore(device, &semaphoreCi, nullptr,
                                    &renderFinishedSemaphores[i]),
                  "vkCreateSemaphore");
    if (err)
      return err;
  }
  acquireRotate = 0;
  imageInFlight.assign(swapchainImages.size(), VK_NULL_HANDLE);
  return Error::success();
}

void Renderer::destroySwapchain() {
  for (VkFramebuffer framebuffer : swapchainFramebuffers)
    vkDestroyFramebuffer(device, framebuffer, nullptr);
  swapchainFramebuffers.clear();
  for (VkImageView imageView : swapchainImageViews)
    vkDestroyImageView(device, imageView, nullptr);
  swapchainImageViews.clear();
  if (swapchain) {
    vkDestroySwapchainKHR(device, swapchain, nullptr);
    swapchain = VK_NULL_HANDLE;
  }
  swapchainImages.clear();
  imageInFlight.clear();
}

void Renderer::destroyResources() {
  for (FrameData &frame : frames) {
    if (frame.commandPool) {
      vkDestroyCommandPool(device, frame.commandPool, nullptr);
      frame.commandPool = VK_NULL_HANDLE;
    }
    if (frame.environmentMemory) {
      vkFreeMemory(device, frame.environmentMemory, nullptr);
      frame.environmentMemory = VK_NULL_HANDLE;
    }
    if (frame.environmentBuffer) {
      vkDestroyBuffer(device, frame.environmentBuffer, nullptr);
      frame.environmentBuffer = VK_NULL_HANDLE;
    }
    frame.environmentPtr = nullptr;
    frame.descriptorSet = VK_NULL_HANDLE;
    frame.commandBuffer = VK_NULL_HANDLE;
  }
  if (descriptorPool) {
    vkDestroyDescriptorPool(device, descriptorPool, nullptr);
    descriptorPool = VK_NULL_HANDLE;
  }
  if (quadVertexMemory) {
    vkFreeMemory(device, quadVertexMemory, nullptr);
    quadVertexMemory = VK_NULL_HANDLE;
  }
  if (quadVertexBuffer) {
    vkDestroyBuffer(device, quadVertexBuffer, nullptr);
    quadVertexBuffer = VK_NULL_HANDLE;
  }
}

void Renderer::destroySyncObjects() {
  for (VkSemaphore semaphore : acquireSemaphores)
    vkDestroySemaphore(device, semaphore, nullptr);
  acquireSemaphores.clear();
  for (VkSemaphore semaphore : renderFinishedSemaphores)
    vkDestroySemaphore(device, semaphore, nullptr);
  renderFinishedSemaphores.clear();
  for (FrameData &frame : frames) {
    if (frame.inFlight)
      vkDestroyFence(device, frame.inFlight, nullptr);
    frame.inFlight = VK_NULL_HANDLE;
  }
}

void Renderer::destroyPipeline() {
  if (pipeline) {
    vkDestroyPipeline(device, pipeline, nullptr);
    pipeline = VK_NULL_HANDLE;
  }
  if (pipelineLayout) {
    vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
    pipelineLayout = VK_NULL_HANDLE;
  }
}

void Renderer::destroyDescriptorSetLayout() {
  if (descriptorSetLayout) {
    vkDestroyDescriptorSetLayout(device, descriptorSetLayout, nullptr);
    descriptorSetLayout = VK_NULL_HANDLE;
  }
}

void Renderer::destroyRenderPass() {
  if (renderPass) {
    vkDestroyRenderPass(device, renderPass, nullptr);
    renderPass = VK_NULL_HANDLE;
  }
}

void Renderer::destroyDevice() {
  if (device) {
    vkDestroyDevice(device, nullptr);
    device = VK_NULL_HANDLE;
  }
}

void Renderer::destroyInstance() {
  if (debugMessenger)
    destroyDebugUtilsMessengerEXT(instance, debugMessenger);
  debugMessenger = VK_NULL_HANDLE;
  if (instance) {
    vkDestroyInstance(instance, nullptr);
    instance = VK_NULL_HANDLE;
  }
}

} // namespace shaderlab::render
