//===- Process.h ----------------------------------------------------------===//
//
// Process utilities for shaderlab.
//
//===----------------------------------------------------------------------===//
#ifndef SHADERLAB_SUPPORT_PROCESS_H
#define SHADERLAB_SUPPORT_PROCESS_H

#include "shaderlab/Support/Error.h"

#include <string>
#include <vector>

namespace shaderlab::sys {

/// Quotes \p arg for a Windows command line, following the rules used by
/// CommandLineToArgvW. An argument is left unquoted unless it is empty or
/// contains whitespace or a double quote. Runs of backslashes preceding a
/// double quote and trailing backslashes are escaped so the argument
/// round-trips.
std::string quoteArgument(const std::string &arg);

/// Runs \p Program with \p Args in \p WorkingDirectory.
///
/// Stdout and stderr are merged into \p Output. Returns the process exit
/// code on success, or an Error if the process could not be launched.
Expected<int> runCommand(const std::string &program,
                         const std::vector<std::string> &args,
                         const std::string &workingDirectory,
                         std::string &output);

} // namespace shaderlab::sys

#endif // SHADERLAB_SUPPORT_PROCESS_H
