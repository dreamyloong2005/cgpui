#pragma once

#include "cgpui/renderer/renderer_commands.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace lab::paint_stream {

// The writers share the same clip/transform rules and fail closed if any
// stack, payload or order append throws, even when the painter catches it.
class WriterState {
 public:
  void push_clip(cgpui::Rect rect);
  void pop_clip();
  void push_metadata(cgpui::PaintMetadata metadata);
  void pop_metadata();

 protected:
  explicit WriterState(std::size_t bytes);
  WriterState(const WriterState&) = delete;
  WriterState& operator=(const WriterState&) = delete;
  ~WriterState() = default;
  bool begin(std::size_t cost);
  template<class Draw> void attach(Draw& draw) const {
    capture(draw.clip_rect, draw.clip_stack, draw.composition_stack, draw.metadata);
  }
  bool valid_ = true;

 private:
  void capture(std::optional<cgpui::Rect>& rect, cgpui::RendererClipStackRecord& clips,
               cgpui::RendererCompositionStackRecord& composition, cgpui::PaintMetadata& metadata) const;
  std::size_t remaining_;
  std::vector<cgpui::Rect> clips_;
  std::vector<cgpui::PaintMetadata> metadata_;
};

} // namespace lab::paint_stream
