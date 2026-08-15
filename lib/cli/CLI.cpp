//===- CLI.cpp ------------------------------------------------------------===//
//
// Implementation of the command-line interface.
//
//===----------------------------------------------------------------------===//
#include "shaderlab/cli/CLI.h"

#include <string>

namespace shaderlab::cli {

Expected<Options> parse(int argc, char **argv) {
  Options result;
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--help" || arg == "-h") {
      result.help = true;
    } else if (arg == "--run") {
      result.mode = Mode::Run;
    } else if (arg == "--fullscreen") {
      result.fullscreen = true;
    } else if (arg == "--windowed") {
      result.fullscreen = false;
    } else if (arg == "--watch") {
      result.watch = true;
    } else if (arg == "--slangc") {
      if (i + 1 >= argc)
        return makeError("shaderlab: option '--slangc' requires a path "
                         "argument");
      result.slangcPath = argv[++i];
    } else if (!arg.empty() && arg[0] == '-') {
      return makeError("shaderlab: unknown option: " + arg);
    } else {
      result.projectDirectory = arg;
    }
  }

  if (result.mode == Mode::Unknown && !result.help)
    return makeError("shaderlab: no command specified; use 'shaderlab --run'");

  return result;
}

} // namespace shaderlab::cli
