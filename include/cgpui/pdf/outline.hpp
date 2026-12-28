#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace cgpui::pdf {

// Preorder. Roots have depth 0. Only local destinations are actionable;
// groups and unsupported actions may have children but no page.
struct PdfBookmark {
  std::string title;
  std::uint32_t depth = 0;
  std::optional<std::uint32_t> page; // zero-based
};

enum class OutlinePhase { idle, loading, ready, error };

struct OutlineStatus {
  OutlinePhase phase = OutlinePhase::idle;
  std::string error;
};

} // namespace cgpui::pdf
