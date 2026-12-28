#include "reader_link_policy_internal.hpp"

#include <initializer_list>

namespace cgpui::pdf::detail {
namespace {

using View = std::string_view;

char lower(char c) {
  return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool letter(char c) { return lower(c) >= 'a' && lower(c) <= 'z'; }
bool digit(char c) { return c >= '0' && c <= '9'; }

bool matches(View name, View lowercase) {
  if (name.size() != lowercase.size()) return false;
  for (std::size_t i = 0; i < name.size(); ++i)
    if (lower(name[i]) != lowercase[i]) return false;
  return true;
}

bool dns_host(View host) {
  if (host.size() > 253 || !host.contains('.')) return false;
  for (;;) {
    const auto dot = host.find('.');
    const auto label = host.substr(0, dot);
    if (label.empty() || label.size() > 63 || label.front() == '-' || label.back() == '-' ||
        matches(label.substr(0, 4), "xn--")) return false;
    if (dot == View::npos) break;
    for (char c : label)
      if (!letter(c) && !digit(c) && c != '-') return false;
    host.remove_prefix(dot + 1);
  }
  // Require an alphabetic final label, excluding numeric address forms
  // including those interpreted as hexadecimal by some URL parsers.
  if (host.size() < 2) return false;
  for (char c : host)
    if (!letter(c)) return false;
  for (View suffix : {"localhost", "localdomain", "local", "lan", "internal",
                      "home", "corp", "arpa", "onion"})
    if (matches(host, suffix)) return false;
  return true;
}

int hex_value(char c) {
  if (digit(c)) return c - '0';
  if (lower(c) >= 'a' && lower(c) <= 'f') return lower(c) - 'a' + 10;
  return -1;
}

bool simple_suffix(View suffix) {
  constexpr View punctuation = "-._~!$&()*+,;=:@/?#";
  bool fragment = false;
  for (std::size_t i = 0; i < suffix.size(); ++i) {
    char c = suffix[i];
    if (c == '#') {
      if (fragment) return false;
      fragment = true;
    } else if (c == '%') {
      if (suffix.size() - i < 3) return false;
      const auto hi = hex_value(suffix[i + 1]), lo = hex_value(suffix[i + 2]);
      if (hi < 0 || hi > 7 || lo < 0) return false;
      c = static_cast<char>(hi * 16 + lo);
      i += 2;
    }
    // Escapes must denote the same restricted ASCII alphabet. In
    // particular, '%' itself cannot introduce another layer of escapes.
    if (!letter(c) && !digit(c) && !punctuation.contains(c)) return false;
  }
  return true;
}

} // namespace

bool allowed_https_link(std::string_view uri) {
  constexpr View scheme = "https://";
  if (uri.size() > 2048 || !uri.starts_with(scheme)) return false;
  uri.remove_prefix(scheme.size());
  const auto host = uri.substr(0, uri.find_first_of("/?#"));
  return dns_host(host) && simple_suffix(uri.substr(host.size()));
}

} // namespace cgpui::pdf::detail
