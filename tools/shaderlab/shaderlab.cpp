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
#include "shaderlab/window/Window.h"

#include <iostream>
#include <string>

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
            << " + " << program->fragmentSource << "\n";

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
               "button to exit\n";
  Error runError = (*renderer)->run();
  if (runError) {
    logError(runError);
    return 1;
  }
  return 0;
}
