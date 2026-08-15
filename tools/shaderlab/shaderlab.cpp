//===- shaderlab.cpp ------------------------------------------------------===//
//
// shaderlab - compile shader source to SPIR-V and render it with Vulkan.
//
// The division of responsibilities: the editor edits, the terminal reports
// compiler diagnostics, and the window shows the rendered image.
//
//===----------------------------------------------------------------------===//
#include "shaderlab/cli/CLI.h"
#include "shaderlab/compile/Compile.h"
#include "shaderlab/discovery/Discovery.h"
#include "shaderlab/interface/Interface.h"
#include "shaderlab/render/Renderer.h"
#include "shaderlab/watch/Watch.h"
#include "shaderlab/window/Window.h"

#include <chrono>
#include <iostream>
#include <string>
#include <vector>

using namespace shaderlab;

namespace {

void printUsage() {
  std::cerr
      << "shaderlab - compile shader source to SPIR-V and render it with "
         "Vulkan\n"
      << "\n"
      << "usage: shaderlab --run [options] [project directory]\n"
      << "\n"
      << "commands:\n"
      << "  --run   compile the shaders in the project directory and render "
         "them\n"
      << "\n"
      << "options:\n"
      << "  --windowed     present in a window (default)\n"
      << "  --fullscreen   present fullscreen\n"
      << "  --watch        recompile and reload the shaders when the source "
         "files change\n"
      << "  --slangc PATH  path to the slangc executable\n"
      << "  --help, -h     show this help\n"
      << "\n"
      << "shader source layout:\n"
      << "  project/\n"
      << "    vertex.slang    optional; a default fullscreen-quad vertex "
         "shader is\n"
      << "                    supplied when absent\n"
      << "    fragment.slang  required\n"
      << "\n"
      << "the environment block:\n"
      << "  struct ShaderlabEnvironment {\n"
      << "    float2 resolution;\n"
      << "    float  time;\n"
      << "    uint   frame;\n"
      << "  };\n"
      << "  ConstantBuffer<ShaderlabEnvironment> shaderlab;\n";
}

void logError(const Error &err) {
  std::cerr << "error: " << err.errorMessage() << "\n";
}

} // namespace

int main(int Argc, char **Argv) {
  Expected<cli::Options> parsed = cli::parse(Argc, Argv);
  if (!parsed) {
    logError(parsed.takeError());
    std::cerr << "run 'shaderlab --help' for usage\n";
    return 1;
  }
  if (parsed->help) {
    printUsage();
    return 0;
  }

  Expected<discovery::Program> program =
      discovery::discover(parsed->projectDirectory);
  if (!program) {
    logError(program.takeError());
    return 1;
  }

  Expected<std::string> slangc = compile::findSlangc(parsed->slangcPath);
  if (!slangc) {
    logError(slangc.takeError());
    return 1;
  }

  std::cout << "shaderlab: compiling "
            << (program->vertexSource.empty() ? "<default vertex shader>"
                                              : program->vertexSource)
            << " + " << program->fragmentSource << std::endl;

  compile::Options compileOptions;
  compileOptions.slangcPath = *slangc;
  Expected<compile::CompiledProgram> compiled =
      compile::compileProgram(*program, compileOptions);
  if (!compiled) {
    logError(compiled.takeError());
    return 1;
  }

  Expected<interface::ProgramInterface> progInterface =
      interface::infer(*compiled);
  if (!progInterface) {
    logError(progInterface.takeError());
    return 1;
  }

  render::Options renderOptions;
  renderOptions.window.title = "shaderlab";
  renderOptions.window.fullscreen = parsed->fullscreen;
  renderOptions.program = std::move(*compiled);
  renderOptions.interface = std::move(*progInterface);

  Expected<std::unique_ptr<render::Renderer>> renderer =
      render::Renderer::create(std::move(renderOptions));
  if (!renderer) {
    logError(renderer.takeError());
    return 1;
  }

  std::cout << "shaderlab: rendering; close the window or press the close "
               "button to exit\n"
            << std::flush;
  if (parsed->watch) {
    std::vector<watch::FileStamp> baseline;
    std::vector<watch::FileStamp> pendingSnapshot;
    bool baselineTaken = false;
    bool pending = false;
    std::chrono::steady_clock::time_point pendingSince{};
    std::chrono::steady_clock::time_point lastReload{};
    std::chrono::steady_clock::time_point missingSince{};
    bool missingReported = false;

    (*renderer)->setReloadHook([&]() -> Error {
      auto now = std::chrono::steady_clock::now();

      Expected<discovery::Program> current =
          discovery::discover(parsed->projectDirectory);
      if (!current) {
        // The sources are transiently unavailable while an editor replaces
        // them. Keep the baseline so the completed save is detected on
        // recovery, and report the failure at most once per episode, only
        // after it has persisted for a while.
        if (missingSince.time_since_epoch().count() == 0)
          missingSince = now;
        bool report = !missingReported &&
                      now - missingSince >= std::chrono::milliseconds(500);
        if (report) {
          missingReported = true;
          logError(current.takeError());
        } else {
          (void)current.takeError();
        }
        pending = false;
        return Error::success();
      }
      missingSince = {};
      missingReported = false;

      std::vector<std::string> paths;
      if (!current->vertexSource.empty())
        paths.push_back(current->vertexSource);
      paths.push_back(current->fragmentSource);

      std::vector<watch::FileStamp> stamps = watch::snapshot(paths);

      // Establish the baseline on the first poll so it comes from the same
      // discovery pass as every comparison.
      if (!baselineTaken) {
        baseline = stamps;
        baselineTaken = true;
        return Error::success();
      }

      if (!pending && !watch::changed(baseline, stamps))
        return Error::success();

      if (!pending) {
        pendingSnapshot = std::move(stamps);
        pending = true;
        pendingSince = now;
        return Error::success();
      }

      if (watch::changed(pendingSnapshot, stamps)) {
        pendingSnapshot = std::move(stamps);
        pendingSince = now;
        return Error::success();
      }

      // Require the change to have persisted for a while so a multi-step save
      // is not compiled mid-write.
      if (now - pendingSince < std::chrono::milliseconds(150))
        return Error::success();

      // Re-verify the sources are still quiescent right before compiling, so
      // a writer that pauses mid-save is never read in a partial state.
      std::vector<watch::FileStamp> settled = watch::snapshot(paths);
      if (watch::changed(pendingSnapshot, settled)) {
        pendingSnapshot = std::move(settled);
        pendingSince = now;
        return Error::success();
      }

      // Cap the reload rate so a burst of edits compiles at most every 500ms.
      if (lastReload.time_since_epoch().count() != 0 &&
          now - lastReload < std::chrono::milliseconds(500)) {
        baseline = std::move(settled);
        pending = false;
        return Error::success();
      }
      lastReload = now;
      pending = false;
      baseline = std::move(settled);

      std::cout << "shaderlab: change detected; recompiling..." << std::endl;
      compile::Options compileOptions;
      compileOptions.slangcPath = *slangc;
      Expected<compile::CompiledProgram> compiled =
          compile::compileProgram(*current, compileOptions);
      if (!compiled) {
        logError(compiled.takeError());
        std::cerr << "shaderlab: keeping previous program; fix the shader to "
                     "reload\n";
        return Error::success();
      }

      Expected<interface::ProgramInterface> progInterface =
          interface::infer(*compiled);
      if (!progInterface) {
        logError(progInterface.takeError());
        return Error::success();
      }

      Error err = (*renderer)->setProgram(std::move(*compiled),
                                          std::move(*progInterface));
      if (err)
        return err;
      std::cout << "shaderlab: shaders reloaded\n" << std::flush;
      return Error::success();
    });
  }
  Error runError = (*renderer)->run();
  if (runError) {
    logError(runError);
    return 1;
  }
  return 0;
}
