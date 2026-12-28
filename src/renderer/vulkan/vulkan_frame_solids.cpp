#include "vulkan_frame_solids_internal.hpp"

namespace cgpui {
namespace {

SolidRect decoration(const auto& item) {
  return {.rect = item.rect, .color = item.color, .clip_rect = item.clip_rect,
          .clip_stack = item.clip_stack, .composition_stack = item.composition_stack,
          .metadata = item.metadata};
}

} // namespace

VulkanFrameSolids::VulkanFrameSolids(std::span<const VulkanFrameDrawOrderEntry> authored,
                                     std::span<const SolidRect> solids,
                                     std::span<const TextSelectionDraw> selections,
                                     std::span<const TextCaretDraw> carets)
    : rects(solids), order(authored) {
  if (selections.empty() && carets.empty()) return;
  merged_.reserve(solids.size() + selections.size() + carets.size());
  resolved_.assign(authored.begin(), authored.end());
  using enum RendererPrimitiveKind;
  for (auto& entry : resolved_) {
    const auto index = entry.command_index;
    switch (entry.primitive_kind) {
      case solid_rect: merged_.push_back(solids[index]); break;
      case text_selection: merged_.push_back(decoration(selections[index])); break;
      case text_caret: merged_.push_back(decoration(carets[index])); break;
      default: continue;
    }
    // Keep even an empty source slot: geometry will skip the draw, not
    // renumber subsequent source_index values or the next pass's entries.
    entry = {solid_rect, merged_.size() - 1};
  }
  rects = merged_;
  order = resolved_;
}

} // namespace cgpui
