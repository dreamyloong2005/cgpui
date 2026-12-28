#include "cgpui/core/utf8.hpp"

#include <cstdint>

namespace cgpui::utf8 {
namespace {

bool validate(std::string_view bytes, bool line) {
  for (std::size_t i = 0; i < bytes.size();) {
    const auto lead = static_cast<unsigned char>(bytes[i++]);
    if (lead < 0x80) {
      if (line && (lead < 0x20 || lead == 0x7f)) return false;
      continue;
    }
    if (lead < 0xc2 || lead > 0xf4) return false;
    const unsigned count = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
    if (count > bytes.size() - i) return false;
    std::uint32_t code = lead & (0x3fU >> count);
    for (unsigned j = 0; j < count; ++j) {
      const auto byte = static_cast<unsigned char>(bytes[i++]);
      if ((byte & 0xc0) != 0x80) return false;
      code = (code << 6) | (byte & 0x3f);
    }
    if ((count == 2 && code < 0x800) || (count == 3 && code < 0x10000) ||
        (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff) return false;
    if (line && (code < 0xa0 || code == 0x2028 || code == 0x2029)) return false;
  }
  return true;
}

} // namespace

bool valid(std::string_view bytes) { return validate(bytes, false); }
bool single_line(std::string_view bytes) { return validate(bytes, true); }

} // namespace cgpui::utf8
