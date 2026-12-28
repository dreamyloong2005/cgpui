#pragma once

#include "cgpui/markdown/document.hpp"

#include <string>
#include <string_view>

namespace demo {

inline std::string notes() {
  std::string source;
  for (int i = 0; i < 5000; ++i) source += "Interval " + std::to_string(i) + "\n\n";
  return source;
}

// IDs identify a block within one document, not across independent parses.
inline bool matches(const cgpui::markdown::Document& doc, std::string_view expected) {
  cgpui::markdown::Document fresh;
  if (doc.source() != expected || !fresh.reset(expected) ||
      fresh.blocks().size() != doc.blocks().size()) return false;
  for (std::size_t i = 0; i < doc.blocks().size(); ++i) {
    const auto actual = doc.blocks()[i], reference = fresh.blocks()[i];
    if (actual.kind != reference.kind || actual.begin != reference.begin ||
        actual.end != reference.end) return false;
  }
  return true;
}

} // namespace demo
