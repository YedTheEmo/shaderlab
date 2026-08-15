//===- Discovery.cpp ------------------------------------------------------===//
//
// Implementation of shader source discovery.
//
//===----------------------------------------------------------------------===//
#include "shaderlab/discovery/Discovery.h"

#include <filesystem>
#include <system_error>

namespace shaderlab::discovery {
namespace fs = std::filesystem;

namespace {

// Language preference order for each stage, tried in order.
constexpr const char *kVertexExtensions[] = {"slang", "glsl", "hlsl", "vert",
                                             "vsh"};
constexpr const char *kFragmentExtensions[] = {"slang", "glsl", "hlsl", "frag",
                                               "fsh"};

std::string findStageFile(const fs::path &directory, std::string_view stage,
                          const char *const extensions[], size_t count) {
  for (size_t i = 0; i < count; ++i) {
    fs::path candidate = directory / (std::string(stage) + "." + extensions[i]);
    std::error_code ec;
    if (fs::is_regular_file(candidate, ec) && !ec)
      return candidate.lexically_normal().string();
  }
  return {};
}

} // namespace

Expected<Program> discover(const std::string &directory) {
  std::error_code ec;
  fs::path projectDir = fs::absolute(directory, ec).lexically_normal();
  if (ec)
    return makeError("shaderlab: cannot resolve project directory '" +
                     directory + "': " + ec.message());

  if (!fs::is_directory(projectDir, ec) || ec)
    return makeError("shaderlab: project directory does not exist: " +
                     projectDir.string());

  Program result;
  result.directory = projectDir.string();
  result.vertexSource = findStageFile(projectDir, "vertex", kVertexExtensions,
                                      std::size(kVertexExtensions));
  result.fragmentSource =
      findStageFile(projectDir, "fragment", kFragmentExtensions,
                    std::size(kFragmentExtensions));

  if (result.fragmentSource.empty())
    return makeError(
        "shaderlab: no fragment shader found in '" + result.directory +
        "'; expected 'fragment.slang' (or fragment.glsl/.hlsl/.frag/.fsh)");

  return result;
}

} // namespace shaderlab::discovery
