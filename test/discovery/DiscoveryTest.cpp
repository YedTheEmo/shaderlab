// Tests for shader source discovery.
#include "../UnitTest.h"

#include "shaderlab/discovery/Discovery.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <vector>

using namespace shaderlab;

namespace {
namespace fs = std::filesystem;

struct ScopedTempDir {
  fs::path path;
  ScopedTempDir() {
    auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    path =
        fs::temp_directory_path() / ("shaderlab-test-" + std::to_string(stamp));
    fs::remove_all(path);
    fs::create_directories(path);
  }
  ~ScopedTempDir() {
    fs::remove_all(path);
  }
};

void writeFile(const fs::path &path, const std::string &contents) {
  std::ofstream out(path, std::ios::binary);
  out << contents;
}

} // namespace

void registerDiscoveryTests(std::vector<test::TestCase> &tests) {
  tests.push_back({"discovery.finds-slang-files", []() {
                     ScopedTempDir dir;
                     writeFile(dir.path / "vertex.slang", "// v");
                     writeFile(dir.path / "fragment.slang", "// f");
                     Expected<discovery::Program> program =
                         discovery::discover(dir.path.string());
                     EXPECT_TRUE(program);
                     if (program) {
                       EXPECT_TRUE(!program->vertexSource.empty());
                       EXPECT_TRUE(!program->fragmentSource.empty());
                     }
                   }});

  tests.push_back({"discovery.vertex-optional", []() {
                     ScopedTempDir dir;
                     writeFile(dir.path / "fragment.slang", "// f");
                     Expected<discovery::Program> program =
                         discovery::discover(dir.path.string());
                     EXPECT_TRUE(program);
                     if (program)
                       EXPECT_TRUE(program->vertexSource.empty());
                   }});

  tests.push_back({"discovery.missing-fragment-errors", []() {
                     ScopedTempDir dir;
                     writeFile(dir.path / "vertex.slang", "// v");
                     Expected<discovery::Program> program =
                         discovery::discover(dir.path.string());
                     EXPECT_TRUE(!program);
                   }});

  tests.push_back({"discovery.missing-directory-errors", []() {
                     Expected<discovery::Program> program =
                         discovery::discover("Z:/does/not/exist");
                     EXPECT_TRUE(!program);
                   }});
}
