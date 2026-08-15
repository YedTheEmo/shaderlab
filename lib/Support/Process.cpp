//===- Process.cpp --------------------------------------------------------===//
//
// Implementation of the process utilities.
//
//===----------------------------------------------------------------------===//
#include "shaderlab/Support/Process.h"

#include <cstdio>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <cstdlib>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace shaderlab::sys {

std::string quoteArgument(const std::string &arg) {
  if (arg.empty())
    return "\"\"";

  bool needsQuoting = false;
  for (char c : arg) {
    if (c == ' ' || c == '\t' || c == '"') {
      needsQuoting = true;
      break;
    }
  }
  if (!needsQuoting)
    return arg;

  std::string quoted;
  quoted.push_back('"');
  size_t backslashes = 0;
  for (char c : arg) {
    if (c == '\\') {
      ++backslashes;
      continue;
    }
    if (c == '"') {
      quoted.append(backslashes * 2 + 1, '\\');
      backslashes = 0;
      quoted.push_back('"');
      continue;
    }
    quoted.append(backslashes, '\\');
    backslashes = 0;
    quoted.push_back(c);
  }
  quoted.append(backslashes * 2, '\\');
  quoted.push_back('"');
  return quoted;
}

namespace {

#ifdef _WIN32
std::wstring toWide(const std::string &s) {
  int length = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
  std::wstring result(static_cast<size_t>(length), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &result[0], length);
  return result;
}
#endif

} // namespace

Expected<int> runCommand(const std::string &program,
                         const std::vector<std::string> &args,
                         const std::string &workingDirectory,
                         std::string &output) {
#ifdef _WIN32
  std::string commandLine = quoteArgument(program);
  for (const std::string &arg : args)
    commandLine += " " + quoteArgument(arg);

  SECURITY_ATTRIBUTES securityAttributes{sizeof(SECURITY_ATTRIBUTES), nullptr,
                                         TRUE};
  HANDLE readPipe = nullptr;
  HANDLE writePipe = nullptr;
  if (!CreatePipe(&readPipe, &writePipe, &securityAttributes, 0))
    return makeError("shaderlab: failed to create process pipe");
  SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

  STARTUPINFOW startupInfo{};
  startupInfo.cb = sizeof(startupInfo);
  startupInfo.dwFlags = STARTF_USESTDHANDLES;
  startupInfo.hStdOutput = writePipe;
  startupInfo.hStdError = writePipe;
  startupInfo.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

  PROCESS_INFORMATION processInfo{};
  std::wstring wideCommand = toWide(commandLine);
  std::wstring wideDirectory =
      workingDirectory.empty() ? std::wstring() : toWide(workingDirectory);
  BOOL created = CreateProcessW(
      nullptr, &wideCommand[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
      nullptr, wideDirectory.empty() ? nullptr : wideDirectory.c_str(),
      &startupInfo, &processInfo);
  CloseHandle(writePipe);
  if (!created) {
    CloseHandle(readPipe);
    DWORD err = GetLastError();
    return makeError("shaderlab: failed to launch '" + program + "': error " +
                     std::to_string(err));
  }
  CloseHandle(processInfo.hThread);

  std::string captured;
  char buffer[4096];
  DWORD bytesRead = 0;
  while (ReadFile(readPipe, buffer, sizeof(buffer), &bytesRead, nullptr) &&
         bytesRead > 0) {
    captured.append(buffer, bytesRead);
  }
  CloseHandle(readPipe);

  WaitForSingleObject(processInfo.hProcess, INFINITE);
  DWORD exitCode = 0;
  GetExitCodeProcess(processInfo.hProcess, &exitCode);
  CloseHandle(processInfo.hProcess);

  output = std::move(captured);
  return static_cast<int>(exitCode);
#else
  std::string commandLine = quoteArgument(program);
  for (const std::string &arg : args)
    commandLine += " " + quoteArgument(arg);

  FILE *pipe = popen(commandLine.c_str(), "r");
  if (!pipe)
    return makeError("shaderlab: failed to launch '" + program + "'");
  std::string captured;
  char buffer[4096];
  size_t read = 0;
  while ((read = fread(buffer, 1, sizeof(buffer), pipe)) > 0)
    captured.append(buffer, read);
  int status = pclose(pipe);
  output = std::move(captured);
  return status;
#endif
}

} // namespace shaderlab::sys
