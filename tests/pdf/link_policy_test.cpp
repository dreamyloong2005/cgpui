#include "../../src/pdf/reader_link_policy_internal.hpp"

#include <initializer_list>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using cgpui::pdf::detail::allowed_https_link;
  using namespace std::string_view_literals;
  for (auto uri : {"https://example.invalid/page/1", "https://EXAMPLE.INVALID",
                   "https://a-b.2.example.org/", "https://example.org?x=1&y=2#here",
                   "https://example.org#section/3?x", "https://example.org/a%2fb/%7E?q=%23",
                   "https://example.org/ab-c.d_~!$&()*+,;=:@/?a=b#c"}) {
    CHECK(allowed_https_link(uri));
  }
  for (auto uri : {"", "https://", "http://example.org", "HTTPS://example.org",
                   " https://example.org", "https:example.org", "https:///example.org",
                   "//example.org", "file:///document", "mailto:name@example.org",
                   "https://user@example.org", "https://user:pass@example.org/",
                   "https://example.org:443", "https://example.org\\other.org/",
                   "https://example%2Eorg", "https://example.org%2fpath", "https://[::1]",
                   "https://127.0.0.1", "https://a.123", "https://a.0x7f", "https://a.b",
                   "https://host", "https://localhost", "https://a.localHOST",
                   "https://a.lOcAl", "https://a.lan", "https://a.internal", "https://home.arpa",
                   "https://a.home", "https://a.corp", "https://a.localdomain", "https://a.onion",
                   "https://.example.org", "https://a..org", "https://example.org.",
                   "https://-a.org", "https://a-.org", "https://a_b.org",
                   "https://xn--fsq.com", "https://www.XN--fsq.com", "https://例.org",
                   "https://example.org/例", "https://example.org/xx yy",
                   "https://example.org/a\"b", "https://example.org/a'b", "https://example.org/a\\b",
                   "https://example.org/#a#b", "https://example.org/?q=%", "https://example.org/%1",
                   "https://example.org/%0G", "https://example.org/%gg", "https://example.org/%250a"}) {
    CHECK(!allowed_https_link(uri));
  }
  CHECK(!allowed_https_link("https://example.org\0.other.org"sv));
  constexpr char hex[] = "0123456789ABCDEF";
  const std::string prefix = "https://example.org/";
  for (int byte = 0; byte <= 255; ++byte) {
    if (byte > 32 && byte < 127 && byte != '"' && byte != '\'' && byte != '\\') continue;
    CHECK(!allowed_https_link(prefix + static_cast<char>(byte)));
    CHECK(!allowed_https_link(prefix + '%' + hex[byte / 16] + hex[byte % 16]));
  }
  const std::string label(63, 'x');
  const auto domain = "https://" + label + "." + label + "." + label + ".";
  CHECK(allowed_https_link(domain + std::string(61, 'a')));
  CHECK(!allowed_https_link(domain + std::string(62, 'a')));
  CHECK(!allowed_https_link("https://" + label + "x.org"));
  const auto full = prefix + std::string(2048 - prefix.size(), 'y');
  CHECK(allowed_https_link(full) && !allowed_https_link(full + 'y'));
}
