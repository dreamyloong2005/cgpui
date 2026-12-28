#include "rect_stream.hpp"
#include "../../../src/ui/ui_paint_internal.hpp"

#include <new>
#include <stdexcept>
#include <utility>

namespace lab::paint_stream {
using namespace cgpui;

void RectStream::append(SolidRect rect) {
  order_.push_back(static_cast<std::uint32_t>(solids_.size()));
  solids_.push_back(std::move(rect));
}

void RectStream::append(RoundedRectDraw rect) {
  order_.push_back(rounded_tag | static_cast<std::uint32_t>(rounded_.size()));
  rounded_.push_back(std::move(rect));
}

// Only reachable after checking the entire source. Other RenderFrame defaults
// can silently discard commands or lower them to a different primitive.
class RectStream::Recorder final : public RenderFrame {
 public:
  explicit Recorder(RectStream& stream) : stream_(stream) {}
  void draw_rect(const SolidRect& rect) override { stream_.append(rect); }
  void draw_rounded_rect(const RoundedRectDraw& rect) override { stream_.append(rect); }
  void clear(Color) override { throw std::logic_error("draw-only recorder"); }
  Result<void> present() override { throw std::logic_error("draw-only recorder"); }

 private:
  RectStream& stream_;
};

std::optional<RectStream> RectStream::pack(const PaintList& list, std::size_t max_inline_bytes) {
  const auto commands = list.commands();
  if (commands.size() > rounded_tag || !list.image_uploads().empty() ||
      !list.image_invalidations().empty() || !list.window_control_regions().empty()) return std::nullopt;
  std::size_t solids = 0;
  for (const auto& command : commands) {
    const bool solid = command.kind == PaintCommandKind::solid_rect;
    if (!solid && command.kind != PaintCommandKind::rounded_rect) return std::nullopt;
    const auto cost = sizeof(std::uint32_t) + (solid ? sizeof(SolidRect) : sizeof(RoundedRectDraw));
    if (cost > max_inline_bytes) return std::nullopt;
    max_inline_bytes -= cost;
    if (solid) ++solids;
  }
  // Publish nothing on allocation failure, including while copying nested
  // clip/composition stacks. The original list is still available for fallback.
  try {
    RectStream result;
    result.order_.reserve(commands.size());
    result.solids_.reserve(solids);
    result.rounded_.reserve(commands.size() - solids);
    Recorder recorder(result);
    for (const auto& command : commands) submit_paint_command_to_frame(recorder, command, nullptr);
    return result;
  } catch (const std::bad_alloc&) {
    return std::nullopt;
  } catch (const std::length_error&) {
    return std::nullopt;
  }
}

std::size_t RectStream::size() const { return order_.size(); }

std::size_t RectStream::inline_bytes() const {
  return order_.size() * sizeof(std::uint32_t) + solids_.size() * sizeof(SolidRect) +
         rounded_.size() * sizeof(RoundedRectDraw);
}

void RectStream::replay(RenderFrame& frame) const {
  for (const auto index : order_) {
    if (index & rounded_tag) frame.draw_rounded_rect(rounded_[index & ~rounded_tag]);
    else frame.draw_rect(solids_[index]);
  }
}

} // namespace lab::paint_stream
