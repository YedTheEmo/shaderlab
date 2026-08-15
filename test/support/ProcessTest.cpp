// Tests for the process utilities.
#include "../UnitTest.h"

#include "shaderlab/Support/Process.h"

#include <string>

using namespace shaderlab;

void registerProcessTests(std::vector<test::TestCase> &tests) {
  tests.push_back({"process.quote-plain", []() {
                     EXPECT_EQ(sys::quoteArgument("abc"), std::string("abc"));
                   }});

  tests.push_back({"process.quote-space", []() {
                     EXPECT_EQ(sys::quoteArgument("a b c"),
                               std::string("\"a b c\""));
                   }});

  tests.push_back({"process.quote-tab", []() {
                     EXPECT_EQ(sys::quoteArgument("a\tb"),
                               std::string("\"a\tb\""));
                   }});

  tests.push_back({"process.quote-empty", []() {
                     EXPECT_EQ(sys::quoteArgument(""), std::string("\"\""));
                   }});

  tests.push_back({"process.quote-embedded-quotes", []() {
                     EXPECT_EQ(sys::quoteArgument("say \"hello\""),
                               std::string("\"say \\\"hello\\\"\""));
                   }});

  tests.push_back({"process.quote-backslashes", []() {
                     EXPECT_EQ(
                         sys::quoteArgument("C:\\Program Files\\Shaderlab"),
                         std::string("\"C:\\Program Files\\Shaderlab\""));
                   }});

  tests.push_back({"process.quote-trailing-backslash", []() {
                     EXPECT_EQ(sys::quoteArgument("C:\\Program Files\\"),
                               std::string("\"C:\\Program Files\\\\\""));
                   }});

  tests.push_back({"process.quote-no-space-backslash", []() {
                     EXPECT_EQ(
                         sys::quoteArgument("C:\\Users\\Administrator\\Docs\\"),
                         std::string("C:\\Users\\Administrator\\Docs\\"));
                   }});

  tests.push_back({"process.quote-lone-quote", []() {
                     EXPECT_EQ(sys::quoteArgument("a\"b"),
                               std::string("\"a\\\"b\""));
                   }});

  tests.push_back({"process.quote-backslash-before-quote", []() {
                     EXPECT_EQ(sys::quoteArgument("x\\\"y"),
                               std::string("\"x\\\\\\\"y\""));
                   }});
}
