// Tests for the command-line interface.
#include "../UnitTest.h"

#include "shaderlab/cli/CLI.h"

#include <vector>

using namespace shaderlab;

namespace {

cli::Options parseArgs(const std::vector<const char *> &args) {
  std::vector<char *> argv;
  for (const char *arg : args)
    argv.push_back(const_cast<char *>(arg));
  Expected<cli::Options> result =
      cli::parse(static_cast<int>(argv.size()), argv.data());
  return result ? std::move(*result) : cli::Options{};
}

} // namespace

void registerCliTests(std::vector<test::TestCase> &tests) {
  tests.push_back({"cli.run-only", []() {
                     const char *args[] = {"shaderlab", "--run"};
                     Expected<cli::Options> result =
                         cli::parse(2, const_cast<char **>(args));
                     EXPECT_TRUE(result);
                     if (result) {
                       EXPECT_EQ(result->mode, cli::Mode::Run);
                       EXPECT_TRUE(!result->fullscreen);
                       EXPECT_EQ(result->projectDirectory, std::string("."));
                     }
                   }});

  tests.push_back({"cli.fullscreen", []() {
                     const char *args[] = {"shaderlab", "--run",
                                           "--fullscreen"};
                     Expected<cli::Options> result =
                         cli::parse(3, const_cast<char **>(args));
                     EXPECT_TRUE(result);
                     if (result)
                       EXPECT_TRUE(result->fullscreen);
                   }});

  tests.push_back({"cli.project-directory", []() {
                     const char *args[] = {"shaderlab", "--run", "proj"};
                     Expected<cli::Options> result =
                         cli::parse(3, const_cast<char **>(args));
                     EXPECT_TRUE(result);
                     if (result)
                       EXPECT_EQ(result->projectDirectory, std::string("proj"));
                   }});

  tests.push_back({"cli.unknown-option", []() {
                     const char *args[] = {"shaderlab", "--frobnicate"};
                     Expected<cli::Options> result =
                         cli::parse(2, const_cast<char **>(args));
                     EXPECT_TRUE(!result);
                   }});

  tests.push_back({"cli.no-command", []() {
                     const char *args[] = {"shaderlab"};
                     Expected<cli::Options> result =
                         cli::parse(1, const_cast<char **>(args));
                     EXPECT_TRUE(!result);
                   }});

  tests.push_back({"cli.watch", []() {
                     const char *args[] = {"shaderlab", "--run", "--watch"};
                     Expected<cli::Options> result =
                         cli::parse(3, const_cast<char **>(args));
                     EXPECT_TRUE(result);
                     if (result)
                       EXPECT_TRUE(result->watch);
                   }});

  tests.push_back({"cli.no-watch-by-default", []() {
                     const char *args[] = {"shaderlab", "--run"};
                     Expected<cli::Options> result =
                         cli::parse(2, const_cast<char **>(args));
                     EXPECT_TRUE(result);
                     if (result)
                       EXPECT_TRUE(!result->watch);
                   }});

  tests.push_back({"cli.help", []() {
                     const char *args[] = {"shaderlab", "--help"};
                     Expected<cli::Options> result =
                         cli::parse(2, const_cast<char **>(args));
                     EXPECT_TRUE(result);
                     if (result)
                       EXPECT_TRUE(result->help);
                   }});
}
