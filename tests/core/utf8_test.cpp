#include "cgpui/core/utf8.hpp"

#include <initializer_list>

int main() {
  using namespace cgpui::utf8;
  using namespace std::string_view_literals;
  for (const auto bytes : {""sv, "Hello 海 🗺️"sv, "\xc2\xa0\xdf\xbf"sv,
                           "\xe0\xa0\x80\xef\xbf\xbf"sv, "\xf0\x90\x80\x80\xf4\x8f\xbf\xbf"sv})
    if (!valid(bytes) || !single_line(bytes)) return 1;
  for (const auto bytes : {"\0"sv, "\r\n"sv, "a\tb"sv, "\x7f"sv, "\xc2\x80"sv, "\xc2\x9f"sv,
                           "\xe2\x80\xa8"sv, "\xe2\x80\xa9"sv})
    if (!valid(bytes) || single_line(bytes)) return 2;
  for (const auto bytes : {"\x80"sv, "\xc0\x80"sv, "\xc2"sv, "\xe0\x80\x80"sv,
                           "\xed\xa0\x80"sv, "\xed\xbf\xbf"sv, "\xf0\x8f\xbf\xbf"sv,
                           "\xf4\x90\x80\x80"sv, "\xf5\x80\x80\x80"sv, "\xf0\x90\x80"sv,
                           "ab\xe2\x80!"sv})
    if (valid(bytes) || single_line(bytes)) return 3;
  return 0;
}
