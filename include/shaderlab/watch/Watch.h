//===- Watch.h ------------------------------------------------------------===//
//
// File-change detection for shaderlab.
//
// The watch module detects when the shader sources of a project have changed.
// Detection is polling-based: callers capture a snapshot of the watched files
// and compare it against a later snapshot. Files that cannot be queried are
// omitted from a snapshot, so a file appearing or disappearing also counts as
// a change.
//
//===----------------------------------------------------------------------===//
#ifndef SHADERLAB_WATCH_WATCH_H
#define SHADERLAB_WATCH_WATCH_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace shaderlab::watch {

/// The identity of a watched file at one point in time.
struct FileStamp {
  /// Normalised path of the file.
  std::string path;

  /// File size in bytes at capture time.
  uintmax_t size = 0;

  /// Last modification time at capture time.
  std::filesystem::file_time_type mtime;
};

/// Captures the current stamps of \p Paths, sorted by path. Files that do not
/// exist (or cannot be queried) are omitted from the result.
std::vector<FileStamp> snapshot(const std::vector<std::string> &paths);

/// Returns whether \p Before and \p After differ: a file added, removed,
/// resized, or touched.
bool changed(const std::vector<FileStamp> &before,
             const std::vector<FileStamp> &after);

} // namespace shaderlab::watch

#endif // SHADERLAB_WATCH_WATCH_H
