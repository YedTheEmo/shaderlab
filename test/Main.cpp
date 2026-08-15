// Test driver for shaderlab unit tests.
#include "UnitTest.h"

#include <exception>
#include <iostream>

void registerCliTests(std::vector<shaderlab::test::TestCase> &tests);
void registerDiscoveryTests(std::vector<shaderlab::test::TestCase> &tests);
void registerCompileTests(std::vector<shaderlab::test::TestCase> &tests);
void registerProcessTests(std::vector<shaderlab::test::TestCase> &tests);
void registerWatchTests(std::vector<shaderlab::test::TestCase> &tests);

int main() {
  std::vector<shaderlab::test::TestCase> &tests = shaderlab::test::registry();
  registerCliTests(tests);
  registerDiscoveryTests(tests);
  registerCompileTests(tests);
  registerProcessTests(tests);
  registerWatchTests(tests);

  for (shaderlab::test::TestCase &test : tests) {
    try {
      test.body();
    } catch (const std::exception &e) {
      std::cerr << "FAIL: " << test.name << " threw: " << e.what() << "\n";
      ++shaderlab::test::failures();
    } catch (...) {
      std::cerr << "FAIL: " << test.name << " threw an unknown exception\n";
      ++shaderlab::test::failures();
    }
  }

  if (shaderlab::test::failures() == 0) {
    std::cout << "All " << tests.size() << " tests passed.\n";
    return 0;
  }
  std::cerr << shaderlab::test::failures() << " test(s) failed.\n";
  return 1;
}
