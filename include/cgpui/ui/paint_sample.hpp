#pragma once

#include "cgpui/renderer/renderer_types.hpp"
#include "cgpui/ui/element_core.hpp"

#include <optional>

namespace cgpui {

enum class PaintCommandKind;
enum class PaintOrigin { unknown, scene, application_theme, window_theme, parameter };

// Explicitly attributed UI paint commands, not backend draws. Indices are
// local to one successful frame. No resource handles or borrowed strings.
struct PaintSample {
  ElementId owner;
  std::size_t index;
  PaintCommandKind kind;
  std::optional<Rect> clip;
  PaintMetadata metadata;
  PaintOrigin origin;
  // The declared box before metadata.transform, not the extent of ink or shadow.
  Rect local_bounds{};
};

} // namespace cgpui
