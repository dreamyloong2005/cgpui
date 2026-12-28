#include "rect_snapshot.hpp"
#include "rect_stream.hpp"

#include <new>
#include <stdexcept>

namespace lab::paint_stream {
using namespace cgpui;
namespace {

class SnapshotFrame final : public RenderFrame {
 public:
  explicit SnapshotFrame(std::vector<PaintCommand>& commands) : commands_(commands) {}

  void draw_rect(const SolidRect& rect) override {
    append(rect, PaintCommandKind::solid_rect);
  }

  void draw_rounded_rect(const RoundedRectDraw& rect) override {
    auto& command = append(rect, PaintCommandKind::rounded_rect);
    command.rounded_rect = RoundedRect{
        .rect = rect.rect, .color = rect.color, .radius = rect.radius,
        .fill_enabled = rect.fill_enabled, .border_color = rect.border_color,
        .border_width = rect.border_width};
  }

  void clear(Color) override { throw std::logic_error("draw-only snapshot"); }
  Result<void> present() override { throw std::logic_error("draw-only snapshot"); }

 private:
  PaintCommand& append(const auto& rect, PaintCommandKind kind) {
    auto& command = commands_.emplace_back();
    command.kind = kind;
    // PaintList also fills this pair for rounded draws; the renderer's
    // clip and composition records belong on the command, not solid_rect.
    command.solid_rect.rect = rect.rect;
    command.solid_rect.color = rect.color;
    command.clip_rect = rect.clip_rect;
    command.clip_stack = rect.clip_stack;
    command.composition_stack = rect.composition_stack;
    command.metadata = rect.metadata;
    return command;
  }

  std::vector<PaintCommand>& commands_;
};

} // namespace

std::optional<std::vector<PaintCommand>> read_rect_commands(
    const RectStream& stream, std::size_t max_inline_bytes) {
  if (stream.size() > max_inline_bytes / sizeof(PaintCommand)) return std::nullopt;
  try {
    std::vector<PaintCommand> commands;
    commands.reserve(stream.size());
    SnapshotFrame frame(commands);
    stream.replay(frame);
    if (commands.size() != stream.size()) return std::nullopt;
    return commands;
  } catch (const std::bad_alloc&) {
    return std::nullopt;
  } catch (const std::length_error&) {
    return std::nullopt;
  }
}

} // namespace lab::paint_stream
