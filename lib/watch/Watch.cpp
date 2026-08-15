//===- Watch.cpp ----------------------------------------------------------===//
//
// Implementation of file-change detection.
//
//===----------------------------------------------------------------------===//
#include "shaderlab/watch/Watch.h"

#include <algorithm>
#include <filesystem>
#include <system_error>

namespace shaderlab::watch {
namespace fs = std::filesystem;

std::vector<FileStamp> snapshot(const std::vector<std::string> &paths) {
  std::vector<FileStamp> result;
  result.reserve(paths.size());
  for (const std::string &path : paths) {
    std::error_code ec;
    if (!fs::is_regular_file(path, ec) || ec)
      continue;
    FileStamp stamp;
    stamp.path = fs::absolute(path, ec).lexically_normal().string();
    if (ec)
      continue;
    stamp.size = fs::file_size(path, ec);
    if (ec)
      continue;
    stamp.mtime = fs::last_write_time(path, ec);
    if (ec)
      continue;
    result.push_back(std::move(stamp));
  }
  std::sort(
      result.begin(), result.end(),
      [](const FileStamp &a, const FileStamp &b) { return a.path < b.path; });
  return result;
}

bool changed(const std::vector<FileStamp> &before,
             const std::vector<FileStamp> &after) {
  if (before.size() != after.size())
    return true;
  for (size_t i = 0; i < before.size(); ++i)
    if (before[i].path != after[i].path || before[i].size != after[i].size ||
        before[i].mtime != after[i].mtime)
      return true;
  return false;
}

} // namespace shaderlab::watch
