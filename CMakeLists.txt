cmake_minimum_required(VERSION 3.25)

project(shaderlab
  VERSION 0.1.0
  DESCRIPTION "Compile shader source to SPIR-V and render it with Vulkan"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "Build type" FORCE)
endif()

set(SHADERLAB_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(SHADERLAB_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}")
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake/modules")
include(ShaderlabMacros)

option(SHADERLAB_ENABLE_TESTS "Build shaderlab tests" OFF)

# --- Vulkan SDK -------------------------------------------------------------
if(NOT DEFINED VULKAN_SDK)
  if(DEFINED ENV{VULKAN_SDK} AND EXISTS "$ENV{VULKAN_SDK}")
    set(VULKAN_SDK "$ENV{VULKAN_SDK}")
  elseif(WIN32)
    file(GLOB _vulkan_sdks "C:/VulkanSDK/*")
    if(_vulkan_sdks)
      list(SORT _vulkan_sdks)
      list(REVERSE _vulkan_sdks)
      list(GET _vulkan_sdks 0 VULKAN_SDK)
    endif()
  endif()
endif()

if(VULKAN_SDK)
  set(ENV{VULKAN_SDK} "${VULKAN_SDK}")
  message(STATUS "shaderlab: using Vulkan SDK at ${VULKAN_SDK}")
else()
  message(STATUS "shaderlab: VULKAN_SDK not found; relying on system Vulkan install")
endif()

find_package(Vulkan REQUIRED)

# --- SDL3 -------------------------------------------------------------------
if(NOT DEFINED SDL3_DIR AND VULKAN_SDK AND EXISTS "${VULKAN_SDK}/cmake/SDL3Config.cmake")
  set(SDL3_DIR "${VULKAN_SDK}/cmake")
endif()
find_package(SDL3 REQUIRED CONFIG)

add_subdirectory(lib)
add_subdirectory(tools)

if(SHADERLAB_ENABLE_TESTS)
  enable_testing()
  add_subdirectory(test)
endif()
