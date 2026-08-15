//===- CLI.h --------------------------------------------------------------===//
//
// Command-line interface for shaderlab.
//
// The terminal owns diagnostics: editor for editing, terminal for compiler
// diagnostics, window for the rendered image.
//
//===----------------------------------------------------------------------===//
#ifndef SHADERLAB_CLI_CLI_H
#define SHADERLAB_CLI_CLI_H

#include "shaderlab/Support/Error.h"

#include <string>

namespace shaderlab::cli {

enum class Mode { Unknown, Run };

struct Options {
  Mode mode = Mode::Unknown;

  /// Print usage and exit.
  bool help = false;

  /// Present fullscreen (default is windowed).
  bool fullscreen = false;

  /// Recompile and reload the shaders when the source files change.
  bool watch = false;

  /// Optional explicit path to the slangc executable.
  std::string slangcPath;

  /// Project directory containing the shader sources.
  std::string projectDirectory = ".";
};

/// Parses the command line. Returns an Error for unknown options or when no
/// command is given.
Expected<Options> parse(int argc, char **argv);

} // namespace shaderlab::cli

#endif // SHADERLAB_CLI_CLI_H
