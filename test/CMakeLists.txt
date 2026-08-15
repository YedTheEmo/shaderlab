shaderlab_add_tool(shaderlab_tests
  Main.cpp
  cli/CLITest.cpp
  discovery/DiscoveryTest.cpp
  compile/CompileTest.cpp
  support/ProcessTest.cpp)
target_link_libraries(shaderlab_tests
  PRIVATE
    shaderlab_cli
    shaderlab_compile
    shaderlab_discovery
    shaderlab_Support)
add_test(NAME shaderlab_tests COMMAND shaderlab_tests)
