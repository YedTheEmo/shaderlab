// Tests for file-change detection.
#include "../UnitTest.h"

#include "shaderlab/watch/Watch.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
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

void registerWatchTests(std::vector<test::TestCase> &tests) {
  tests.push_back({"watch.unchanged", []() {
                     ScopedTempDir dir;
                     fs::path file = dir.path / "fragment.slang";
                     writeFile(file, "// f");
                     std::vector<std::string> paths = {file.string()};
                     std::vector<watch::FileStamp> first =
                         watch::snapshot(paths);
                     std::vector<watch::FileStamp> second =
                         watch::snapshot(paths);
                     EXPECT_EQ(first.size(), size_t{1});
                     EXPECT_TRUE(!watch::changed(first, second));
                   }});

  tests.push_back({"watch.modified", []() {
                     ScopedTempDir dir;
                     fs::path file = dir.path / "fragment.slang";
                     writeFile(file, "// f");
                     std::vector<std::string> paths = {file.string()};
                     std::vector<watch::FileStamp> before =
                         watch::snapshot(paths);
                     writeFile(file, "// f\n// changed");
                     std::vector<watch::FileStamp> after =
                         watch::snapshot(paths);
                     EXPECT_TRUE(watch::changed(before, after));
                   }});

  tests.push_back({"watch.missing-omitted", []() {
                     ScopedTempDir dir;
                     std::vector<std::string> paths = {
                         (dir.path / "missing.slang").string()};
                     EXPECT_TRUE(watch::snapshot(paths).empty());
                   }});

  tests.push_back({"watch.appeared", []() {
                     ScopedTempDir dir;
                     fs::path file = dir.path / "fragment.slang";
                     std::vector<std::string> paths = {file.string()};
                     std::vector<watch::FileStamp> before =
                         watch::snapshot(paths);
                     EXPECT_TRUE(before.empty());
                     writeFile(file, "// f");
                     std::vector<watch::FileStamp> after =
                         watch::snapshot(paths);
                     EXPECT_TRUE(watch::changed(before, after));
                   }});

  tests.push_back({"watch.removed", []() {
                     ScopedTempDir dir;
                     fs::path file = dir.path / "fragment.slang";
                     writeFile(file, "// f");
                     std::vector<std::string> paths = {file.string()};
                     std::vector<watch::FileStamp> before =
                         watch::snapshot(paths);
                     fs::remove(file);
                     std::vector<watch::FileStamp> after =
                         watch::snapshot(paths);
                     EXPECT_TRUE(watch::changed(before, after));
                   }});
}
