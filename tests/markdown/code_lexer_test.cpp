#include "../../src/markdown/code_internal.hpp"

#include <initializer_list>
#include <iostream>
#include <string>

// MSVC's legacy preprocessor cannot stringify raw literals containing escapes.
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "lexer mismatch at line " << __LINE__ << '\n'; return 1; } } while (false)

namespace {
using namespace cgpui::markdown::detail;
using enum CodeLanguage;
using enum CodeToken;
using View = std::string_view;

struct Expected {
  View text;
  CodeToken token;
};

// Visible and skipped lines must give the next line the same starting state.
bool matches(View line, CodeLanguage language, std::initializer_list<Expected> expected,
             bool already_open = false, bool still_open = false) {
  CodeState visible{already_open}, skipped{already_open};
  std::vector<CodeSpan> spans;
  lex_code(line, language, visible, &spans);
  lex_code(line, language, skipped, nullptr);
  if (visible.block_comment != still_open || skipped.block_comment != still_open ||
      spans.size() != expected.size()) return false;
  auto boundary = [line](std::size_t pos) {
    return pos == line.size() || (pos < line.size() && (line[pos] & 0xc0) != 0x80);
  };
  std::size_t index = 0, previous = 0;
  for (const auto& [text, token] : expected) {
    const auto span = spans[index++];
    if (span.begin < previous || span.end <= span.begin ||
        !boundary(span.begin) || !boundary(span.end) || span.token != token ||
        line.substr(span.begin, span.end - span.begin) != text) return false;
    previous = span.end;
  }
  return true;
}
} // namespace

int main() {
  CHECK(matches("/* return 42 */ \"hello\" //", plain, {}, true));
  CHECK(matches("auto x = true; if (!x) return nullptr; // false",
                cpp, {{"auto", keyword}, {"true", keyword}, {"if", keyword},
                      {"return", keyword}, {"nullptr", keyword}, {"// false", comment}}));
  CHECK(matches("int2 bool_ _return truex 变量int return值 猫123 nullptr中 123abc", cpp, {}));
  std::vector<CodeSpan> offsets;
  CodeState state;
  lex_code("猫 int 变量 = 42;", cpp, state, &offsets);
  CHECK(offsets == std::vector<CodeSpan>{{4, 7, keyword}, {17, 19, number}});

  CHECK(matches("1'234'567ULL + .25f - 6e-12 + 42. + 0xCA'FEu + 0x1.8p+2 + 0b10'01",
                cpp, {{"1'234'567ULL", number}, {".25f", number}, {"6e-12", number},
                      {"42.", number}, {"0xCA'FEu", number}, {"0x1.8p+2", number},
                      {"0b10'01", number}}));
  CHECK(matches("0xE+2-3/4 // 5", cpp, {{"0xE", number}, {"2", number}, {"3", number},
                                        {"4", number}, {"// 5", comment}}));
  CHECK(matches(R"('x' '\'' '9' "/* \"true\" // 中" // "/*")", cpp,
                {{"'x'", literal}, {R"('\'')", literal}, {"'9'", literal},
                 {R"("/* \"true\" // 中")", literal}, {R"(// "/*")", comment}}));
  CHECK(matches(R"("unclosed // /* \)", cpp, {{R"("unclosed // /* \)", literal}}));
  CHECK(matches("'/*", cpp, {{"'/*", literal}}));
  CHECK(matches("int x = 1'000; /* if \"", cpp,
                {{"int", keyword}, {"1'000", number}, {"/* if \"", comment}}, false, true));
  CHECK(matches("", cpp, {}, true, true));
  CHECK(matches("/*/", cpp, {{"/*/", comment}}, false, true));
  CHECK(matches("*/return/**/false/*again", cpp,
                {{"*/", comment}, {"return", keyword}, {"/**/", comment},
                 {"false", keyword}, {"/*again", comment}}, true, true));
  CHECK(matches("/* nested // */ \"*/\" 7", cpp,
                {{"/* nested // */", comment}, {"\"*/\"", literal}, {"7", number}}, true));
  CHECK(matches("/*one*//*two*/", cpp, {{"/*one*/", comment}, {"/*two*/", comment}}));

  CHECK(matches(R"({"if":"// /* \"true\" 7", "📝":[-12.5e+3,0,true,false,null]})", json,
                {{"\"if\"", literal}, {R"("// /* \"true\" 7")", literal}, {"\"📝\"", literal},
                 {"-12.5e+3", number}, {"0", number}, {"true", keyword},
                 {"false", keyword}, {"null", keyword}}, true));
  CHECK(matches("int, nullptr, nullish, 真true, 02, 1e+, 0xBA, 12u, // /*", json, {}));
  CHECK(matches("/* true */ 'word' null", json, {{"true", keyword}, {"null", keyword}}));
  CHECK(matches("\"trailing\\", json, {{"\"trailing\\", literal}}));

  // A clipped viewport can start inside a long C++ block comment.
  lex_code("1'000 /*", cpp, state, nullptr);
  lex_code(std::string(20000, '"'), cpp, state, nullptr);
  CHECK(state.block_comment);
  offsets.clear();
  lex_code("*/ bool", cpp, state, &offsets);
  CHECK(!state.block_comment && offsets == std::vector<CodeSpan>{{0, 2, comment}, {3, 7, keyword}});
  return 0;
}
