// Minimal unit-test harness for shaderlab.
#ifndef SHADERLAB_TEST_UNITTEST_H
#define SHADERLAB_TEST_UNITTEST_H

#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace shaderlab::test {

struct TestCase {
  std::string name;
  std::function<void()> body;
};

inline std::vector<TestCase> &registry() {
  static std::vector<TestCase> tests;
  return tests;
}

inline int &failures() {
  static int count = 0;
  return count;
}

} // namespace shaderlab::test

#define EXPECT_TRUE(Expr)                                                      \
  do {                                                                         \
    if (!(Expr)) {                                                             \
      std::cerr << "FAIL: " #Expr " (" << __FILE__ << ":" << __LINE__          \
                << ")\n";                                                      \
      ++::shaderlab::test::failures();                                         \
    }                                                                          \
  } while (false)

#define EXPECT_EQ(A, B)                                                        \
  do {                                                                         \
    auto ActualA = (A);                                                        \
    auto ActualB = (B);                                                        \
    if (!(ActualA == ActualB)) {                                               \
      std::cerr << "FAIL: " #A " == " #B " (" << __FILE__ << ":" << __LINE__   \
                << ")\n";                                                      \
      ++::shaderlab::test::failures();                                         \
    }                                                                          \
  } while (false)

#endif // SHADERLAB_TEST_UNITTEST_H
