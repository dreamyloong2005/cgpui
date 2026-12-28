#include "../renderer-neutral/effect_fixture.hpp"
#include "cgpui/renderer/effect_draw.hpp"
#include "cgpui/ui/ui.hpp"
#include "ui_paint_internal.hpp"

namespace {
using namespace cgpui;

class Fallback : public RenderFrame {
 public:
  void clear(Color) override {}
  void draw_rect(const SolidRect& rect) override { drawn.push_back(rect); }
  Result<void> present() override { return {}; }
  std::vector<SolidRect> drawn;
};

class Recording final : public Fallback {
 public:
  void draw_effect(const EffectDraw& draw) override { effects.push_back(draw); }
  std::vector<EffectDraw> effects;
};
} // namespace

int main() {
  PaintList list;
  ShaderParams params;
  const Rect bar{{3, 4}, {100, 20}};
  constexpr Color placeholder{1, 0, 1, 1};
  auto program = EffectProgram::load(effect_test::package());
  if (!program) return 1;
  list.push_clip({{5, 6}, {80, 15}});
  list.push_metadata({.opacity = .75f});
  params.v[0][0] = .25f;
  list.draw_effect(bar, *program, params, placeholder, 1);
  params.v[0][0] = .75f;
  list.draw_effect(bar, *program, params, placeholder, 2);
  list.pop_metadata();
  list.pop_clip();
  program->reset();
  list.draw_effect(bar, {}, {}, placeholder);
  Recording frame;
  Fallback fallback;
  FrameStatistics stats;
  for (const auto& command : list.commands()) {
    submit_paint_command_to_frame(frame, command, &stats);
    submit_paint_command_to_frame(fallback, command, nullptr);
  }
  if (frame.effects.size() != 2 || frame.drawn.size() != 1 || fallback.drawn.size() != 3 ||
      stats.effect_command_count != 2 || stats.solid_rect_command_count != 1 ||
      stats.submitted_command_count != 3) return 2;
  const auto& a = frame.effects.front();
  const auto& b = frame.effects.back();
  if (!a.program || a.program != b.program || a.params.v[0][0] != .25f ||
      b.params.v[0][0] != .75f || a.time != 1 || b.time != 2) return 3;
  const auto& rect = fallback.drawn.front();
  return rect.clip_rect && rect.clip_rect->size.width == 80 && rect.metadata.opacity == .75f &&
      rect.color.r == 1 && rect.color.b == 1 && a.fallback.rect.origin.x == 3 ? 0 : 4;
}
