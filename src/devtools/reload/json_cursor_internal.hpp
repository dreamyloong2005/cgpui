#pragma once

#include <cstddef>
#include <set>
#include <string>
#include <string_view>

namespace cgpui::devtools::detail {

// Fixed-depth object grammar. No generic DOM, expression evaluator or recursive descent
// into arbitrary values. Invalid input throws LiveError inside parse_live_config only.
class JsonCursor {
 public:
  explicit JsonCursor(std::string_view input);
  [[noreturn]] void fail(std::string message) const;
  void expect(char token);
  bool consume(char token);
  std::string string();
  float number();
  bool boolean();
  void finish();

  void object(auto member) {
    expect('{');
    if (consume('}')) return;
    std::set<std::string> names;
    do {
      const auto name = string();
      if (!names.insert(name).second) fail("duplicate key: " + name);
      expect(':');
      member(name);
    } while (consume(','));
    expect('}');
  }

 private:
  void space();
  void digits();
  char escaped();
  std::string_view input_;
  std::size_t pos_ = 0;
};

} // namespace cgpui::devtools::detail
