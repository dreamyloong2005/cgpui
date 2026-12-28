#pragma once

#include "preview_restore.hpp"

#include <cstdint>
#include <optional>

namespace inspector {

// Owned only by lab_preview's UI thread. No process or native handles cross the pipe.
struct PreviewHandoff {
  struct Mark {
    PreviewSeed state;
    std::uint64_t generation_a, generation_b;
    std::uint64_t edits_a, edits_b;
  };
  bool enabled = false;
  bool paused = false;
  bool staged = false;
  std::uint64_t held_generation = 0;
  std::optional<Mark> mark;
};

} // namespace inspector
