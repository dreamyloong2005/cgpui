#pragma once

#include "preview_internal.hpp"

namespace cgpui::markdown::detail {

// Borrowed for one drag event, never stored across a layout. Outside is
// an absolute source edge; glyphs are local source bytes of the label
// only, without its generated image prefix or the destination.
struct LabelHit {
  std::size_t outside;
  const PreviewDestination* link = nullptr;
  std::size_t base = 0, index = 0;
  std::span<const std::size_t> glyphs{};
  std::string_view raw{};
};

[[nodiscard]] LabelHit label_hit(const Preview& row, std::string_view raw, std::size_t base,
                                 std::size_t byte, bool left);
[[nodiscard]] bool label_drag(const LabelHit& press, const LabelHit& move,
                              std::size_t& anchor, std::size_t& head);

} // namespace cgpui::markdown::detail
