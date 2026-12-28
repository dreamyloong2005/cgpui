#pragma once

#include "cgpui/ui/runtime_input_state.hpp"

#include <cstdint>
#include <optional>

namespace inspector {

// An observed change, not a claim that the preceding event caused it.
// Retain identifiers and a window focus flag only, never pointer coordinates.
struct InputOwners {
  std::optional<cgpui::ElementId> focus;
  std::optional<cgpui::ViewId> view;
  std::optional<cgpui::PointerCaptureOwner> capture;
  bool window_focused = false;
  friend bool operator==(const InputOwners&, const InputOwners&) = default;
};

struct InputChange {
  InputOwners before, after;
  std::uint64_t observed_at;
};

} // namespace inspector
