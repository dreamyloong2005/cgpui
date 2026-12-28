#pragma once

#include "cgpui/ui/grid_css.hpp"

#include <map>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace grid_wpt {

inline std::string encode(std::string_view text) {
  constexpr char digits[] = "0123456789abcdef";
  std::string out;
  for (unsigned char c : text) {
    out += digits[c >> 4];
    out += digits[c & 15];
  }
  return out.empty() ? "-" : out;
}

inline std::string decode(std::istream& in) {
  std::string token;
  in >> token;
  if (token == "-") return {};
  if (token.empty() || token.size() % 2) throw std::runtime_error("bad hex");
  auto nibble = [](char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    throw std::runtime_error("bad hex digit");
  };
  std::string out;
  for (std::size_t i = 0; i < token.size(); i += 2)
    out += static_cast<char>(nibble(token[i]) * 16 + nibble(token[i + 1]));
  return out;
}

struct Box {
  std::string css;
  std::map<std::string, float> values;
  std::string tracks;
  std::string default_family;

  float get(const std::string& key, float fallback = 0) const {
    const auto it = values.find(key);
    return it == values.end() ? fallback : it->second;
  }
};

struct Request {
  std::string kind, property, css, to, underlying;
  float progress = 0;
  bool roundtrip = false, add_from = false, add_to = false;
  cgpui::GridCssContext context;
  std::vector<Box> boxes;
};

inline Request read_request(std::istream& in) {
  Request r;
  in >> r.kind;
  r.property = decode(in);
  r.css = decode(in);
  r.to = decode(in);
  r.underlying = decode(in);
  auto& c = r.context;
  int boxes = 0;
  in >> r.progress >> r.roundtrip >> r.add_from >> r.add_to >>
      c.em >> c.rem >> c.ex >> c.ch >> c.viewport_width >> c.viewport_height >>
      c.sibling_index >> c.sibling_count >> c.container_width >> c.container_height >> boxes;
  if (boxes < 1 || boxes > 10000) throw std::runtime_error("bad box count");
  for (int i = 0; i < boxes; ++i) {
    auto& box = r.boxes.emplace_back();
    box.css = decode(in);
    box.tracks = decode(in);
    int count = 0;
    in >> count;
    if (count < 0 || count > 128) throw std::runtime_error("bad box field count");
    for (int k = 0; k < count; ++k) {
      std::string name;
      in >> name;
      if (name == "default_family") {
        box.default_family = decode(in);
        if (box.default_family.empty() || box.default_family.size() > 256 ||
            box.default_family.find('\0') != std::string::npos)
          throw std::runtime_error("invalid document default font family");
      } else {
        in >> box.values[name];
      }
    }
  }
  std::string extra;
  if (!in || in >> extra) throw std::runtime_error("bad request");
  const auto profile = r.boxes.front().get("grid_profile");
  if (profile == 1) r.context.profile = cgpui::GridCssProfile::lanes;
  else if (profile == 2) r.context.profile = cgpui::GridCssProfile::non_lanes;
  else if (profile != 0) throw std::runtime_error("unknown Grid grammar");
  return r;
}

template<class T>
T checked(cgpui::Result<T> value) {
  if (!value) throw std::runtime_error(value.error().message);
  return std::move(*value);
}

} // namespace grid_wpt
