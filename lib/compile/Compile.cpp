//===- Compile.cpp --------------------------------------------------------===//
//
// Implementation of shader compilation.
//
//===----------------------------------------------------------------------===//
#include "shaderlab/compile/Compile.h"

#include "shaderlab/Support/Process.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace shaderlab::compile {
namespace fs = std::filesystem;

namespace {

std::string stripAnsi(const std::string &s) {
  std::string result;
  result.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '\x1b') {
      ++i;
      if (i < s.size() && s[i] == '[') {
        ++i;
        while (i < s.size() && s[i] != 'm' && s[i] != 'K' && s[i] != 'J')
          ++i;
      }
      continue;
    }
    result.push_back(s[i]);
  }
  return result;
}

std::string findInPath(const std::string &name) {
#ifdef _WIN32
  constexpr char kPathSeparator = ';';
#else
  constexpr char kPathSeparator = ':';
#endif
  const char *pathEnv = std::getenv("PATH");
  if (!pathEnv)
    return {};
  std::string paths = pathEnv;
  size_t start = 0;
  while (start <= paths.size()) {
    size_t end = paths.find(kPathSeparator, start);
    std::string dir = paths.substr(
        start, end == std::string::npos ? std::string::npos : end - start);
    if (!dir.empty()) {
      std::error_code ec;
      fs::path candidate = fs::path(dir) / name;
      if (fs::is_regular_file(candidate, ec) && !ec)
        return candidate.lexically_normal().string();
    }
    if (end == std::string::npos)
      break;
    start = end + 1;
  }
  return {};
}

std::string findSlangcInVulkanSdk() {
  std::vector<fs::path> candidates;
  const char *sdk = std::getenv("VULKAN_SDK");
  if (sdk && *sdk)
    candidates.push_back(fs::path(sdk) / "Bin" / "slangc.exe");
#ifdef _WIN32
  std::error_code ec;
  fs::path sdkRoot = "C:/VulkanSDK";
  if (fs::is_directory(sdkRoot, ec) && !ec) {
    for (const auto &entry : fs::directory_iterator(
             sdkRoot, fs::directory_options::skip_permission_denied, ec)) {
      if (ec)
        break;
      if (entry.is_directory(ec) && !ec)
        candidates.push_back(entry.path() / "Bin" / "slangc.exe");
    }
  }
#endif
  for (const auto &candidate : candidates) {
    std::error_code candidateEc;
    if (fs::is_regular_file(candidate, candidateEc) && !candidateEc)
      return candidate.lexically_normal().string();
  }
  return {};
}

std::string uniqueScratchSuffix() {
  auto now = std::chrono::steady_clock::now().time_since_epoch();
  return std::to_string(
      std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
}

Expected<CompiledShader> compileStage(const std::string &slangcPath,
                                      const std::string &sourcePath,
                                      std::string_view stage,
                                      const fs::path &scratchDir) {
  fs::path outPath = scratchDir / (std::string(stage) + ".spv");

  std::vector<std::string> args = {
      sourcePath,         "-target", "spirv",          "-stage",
      std::string(stage), "-entry",  "main",           "-profile",
      "spirv_1_5",        "-o",      outPath.string(),
  };

  std::string output;
  Expected<int> exit = sys::runCommand(
      slangcPath, args, fs::path(sourcePath).parent_path().string(), output);
  if (!exit)
    return exit.takeError();
  output = stripAnsi(output);

  if (*exit != 0) {
    std::string detail =
        output.empty() ? ("slangc exited with code " + std::to_string(*exit))
                       : output;
    return makeError(std::move(detail));
  }

  // Forward compiler warnings to the terminal.
  if (!output.empty())
    std::cerr << output;

  std::ifstream in(outPath, std::ios::binary);
  if (!in)
    return makeError("shaderlab: failed to open compiled SPIR-V: " +
                     outPath.string());
  in.seekg(0, std::ios::end);
  std::streamsize size = in.tellg();
  in.seekg(0, std::ios::beg);
  if (size % 4 != 0)
    return makeError("shaderlab: SPIR-V output is not 32-bit aligned: " +
                     outPath.string());

  CompiledShader result;
  result.sourcePath = sourcePath;
  result.stage = std::string(stage);
  result.spirv.resize(static_cast<size_t>(size) / 4);
  in.read(reinterpret_cast<char *>(result.spirv.data()), size);
  return result;
}

} // namespace

const char *getDefaultVertexSource() {
  return R"(
// shaderlab default fullscreen-quad vertex shader.
// The quad covers the entire window; UV origin is the top-left corner.
struct VertexOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
};

VertexOutput main(
    [[vk::location(0)]] float2 position,
    [[vk::location(1)]] float2 uv) {
  VertexOutput output;
  output.position = float4(position, 0.0, 1.0);
  output.uv = uv;
  return output;
}
)";
}

Expected<std::string> findSlangc(const std::string &hint) {
  if (!hint.empty()) {
    std::error_code ec;
    if (fs::is_regular_file(hint, ec) && !ec)
      return fs::absolute(hint, ec).lexically_normal().string();
    return makeError("shaderlab: slangc not found at '" + hint + "'");
  }

  if (std::string found = findInPath("slangc.exe"); !found.empty())
    return found;
  if (std::string found = findInPath("slangc"); !found.empty())
    return found;
  if (std::string found = findSlangcInVulkanSdk(); !found.empty())
    return found;

  return makeError(
      "shaderlab: could not find slangc; pass its path with --slangc <path> "
      "or install a Vulkan SDK that bundles slangc");
}

Expected<CompiledProgram> compileProgram(const discovery::Program &program,
                                         const Options &options) {
  std::string slangcPath = options.slangcPath;
  if (slangcPath.empty()) {
    Expected<std::string> found = findSlangc("");
    if (!found)
      return found.takeError();
    slangcPath = *found;
  }

  std::error_code ec;
  fs::path scratchDir =
      fs::temp_directory_path(ec) / ("shaderlab-" + uniqueScratchSuffix());
  if (ec)
    return makeError("shaderlab: cannot locate the temporary directory: " +
                     ec.message());
  fs::create_directories(scratchDir, ec);
  if (ec)
    return makeError("shaderlab: cannot create scratch directory: " +
                     ec.message());

  CompiledProgram result;

  std::string vertexSource = program.vertexSource;
  bool defaultVertex = vertexSource.empty();
  if (defaultVertex) {
    vertexSource = (scratchDir / "default_vertex.slang").string();
    std::ofstream out(vertexSource, std::ios::binary);
    if (!out)
      return makeError("shaderlab: cannot write generated vertex shader");
    out << getDefaultVertexSource();
  }

  Expected<CompiledShader> vertex =
      compileStage(slangcPath, vertexSource, "vertex", scratchDir);
  if (!vertex)
    return vertex.takeError();
  if (defaultVertex)
    vertex->sourcePath.clear();
  result.vertex = std::move(*vertex);

  Expected<CompiledShader> fragment =
      compileStage(slangcPath, program.fragmentSource, "fragment", scratchDir);
  if (!fragment)
    return fragment.takeError();
  result.fragment = std::move(*fragment);

  fs::remove_all(scratchDir, ec);
  return result;
}

} // namespace shaderlab::compile
