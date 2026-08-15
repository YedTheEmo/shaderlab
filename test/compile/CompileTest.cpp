// Tests for shader compilation via slangc.
#include "../UnitTest.h"

#include "shaderlab/compile/Compile.h"
#include "shaderlab/discovery/Discovery.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <vector>

using namespace shaderlab;

namespace {
namespace fs = std::filesystem;

constexpr const char *kFragmentSource = R"(
struct ShaderlabEnvironment {
  float2 resolution;
  float time;
  uint frame;
};
[[vk::binding(0, 0)]]
ConstantBuffer<ShaderlabEnvironment> shaderlab;

float4 main(float2 uv : TEXCOORD0) : SV_Target {
  return float4(uv.x, uv.y, shaderlab.time, 1.0);
}
)";
} // namespace

void registerCompileTests(std::vector<test::TestCase> &tests) {
  tests.push_back({"compile.finds-slangc", []() {
                     Expected<std::string> slangc = compile::findSlangc("");
                     EXPECT_TRUE(slangc);
                   }});

  tests.push_back(
      {"compile.fragment-to-spirv", []() {
         auto stamp =
             std::chrono::steady_clock::now().time_since_epoch().count();
         fs::path dir = fs::temp_directory_path() /
                        ("shaderlab-compile-test-" + std::to_string(stamp));
         fs::create_directories(dir);
         {
           std::ofstream out(dir / "fragment.slang", std::ios::binary);
           out << kFragmentSource;
         }

         Expected<compile::CompiledProgram> program = compile::compileProgram(
             discovery::Program{dir.string(), "",
                                (dir / "fragment.slang").string()},
             compile::Options{});
         EXPECT_TRUE(program);
         if (program) {
           // The default quad vertex shader is supplied when the
           // project has no vertex shader.
           EXPECT_TRUE(program->vertex.spirv.size() > 0);
           EXPECT_TRUE(program->fragment.spirv.size() > 0);
         }
         fs::remove_all(dir);
       }});
}
