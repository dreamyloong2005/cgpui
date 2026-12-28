#include "rect_writer.hpp"
#include "../../../src/ui/ui_paint_internal.hpp"
#include "../../renderer-neutral/effect_fixture.hpp"

#include <cstdint>
#include <variant>
#include <vector>

namespace {
using namespace cgpui;
using lab::paint_stream::RectStream;

// Independent of the stream's order encoding and per-kind storage.
using Draw = std::variant<SolidRect, RoundedRectDraw>;
struct Recording final : RenderFrame {
  std::vector<Draw> draws;
  bool unexpected = false;
  void draw_rect(const SolidRect& r) override { draws.emplace_back(r); }
  void draw_rounded_rect(const RoundedRectDraw& r) override { draws.emplace_back(r); }
  void clear(Color) override { unexpected = true; }
  Result<void> present() override { unexpected = true; return {}; }
  void draw_effect(const EffectDraw&) override { unexpected = true; }
  void draw_box_shadow(const BoxShadowDraw&) override { unexpected = true; }
  void draw_backdrop_blur(const BackdropBlurDraw&) override { unexpected = true; }
  void draw_text(const TextDraw&) override { unexpected = true; }
  void draw_text_selection(const TextSelectionDraw&) override { unexpected = true; }
  void draw_text_caret(const TextCaretDraw&) override { unexpected = true; }
  void draw_image(const ImageDraw&) override { unexpected = true; }
  void upload_image(const ImageAsset&) override { unexpected = true; }
  void invalidate_image(ImageAssetId) override { unexpected = true; }
};

bool same(Rect a, Rect b) {
  return a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
         a.size.width == b.size.width && a.size.height == b.size.height;
}

bool same(Color a, Color b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

bool common(const auto& a, const auto& b) {
  return same(a.rect, b.rect) && same(a.color, b.color) &&
         a.clip_rect.has_value() == b.clip_rect.has_value() &&
         (!a.clip_rect || same(*a.clip_rect, *b.clip_rect)) &&
         a.clip_stack == b.clip_stack && a.composition_stack == b.composition_stack &&
         a.metadata == b.metadata;
}

bool matches(const Draw& left, const Draw& right) {
  if (left.index() != right.index()) return false;
  if (const auto* r = std::get_if<SolidRect>(&left)) return common(*r, std::get<SolidRect>(right));
  const auto& a = std::get<RoundedRectDraw>(left);
  const auto& b = std::get<RoundedRectDraw>(right);
  return common(a, b) && a.fill_enabled == b.fill_enabled && a.border_width == b.border_width &&
         a.border_color.has_value() == b.border_color.has_value() &&
         (!a.border_color || same(*a.border_color, *b.border_color)) &&
         a.radius.top_left == b.radius.top_left && a.radius.top_right == b.radius.top_right &&
         a.radius.bottom_left == b.radius.bottom_left && a.radius.bottom_right == b.radius.bottom_right;
}

constexpr Rect box{{3, 4}, {80, 50}};
constexpr Color red{1, .25F, .125F, .5F}, blue{.125F, .375F, 1, .75F};
constexpr auto radii = BorderRadii::corners(1, 2, 3, 4);

void paint(auto& source) {
  source.fill_rect(box, red);
  source.fill_rounded_rect(box, blue, radii);
  source.fill_stroked_rounded_rect(box, red, radii, blue, 1.25F);
  for (int i = 0; i < 10; ++i) {
    source.push_metadata({.opacity = .875F, .transform = AffineTransform::translation(1, 2)});
    source.push_clip(box);
  }
  source.stroke_rounded_rect(box, blue, radii, 3);
  source.fill_rect({{5, 6}, {40, 20}}, red);
  source.push_clip({{500, 600}, {1, 1}}); // Empty intersection still reaches the renderer.
  source.fill_stroked_rounded_rect(box, blue, radii, red, 0);
  source.pop_clip();
  for (int i = 0; i < 10; ++i) {
    source.pop_clip();
    source.pop_metadata();
  }
  source.fill_rect(box, blue);
}

bool mixed() {
  PaintList source;
  paint(source);
  Recording reference;
  for (const auto& c : source.commands()) submit_paint_command_to_frame(reference, c, nullptr);
  if (reference.unexpected || reference.draws.size() != 7) return false;
  const auto* stroke = std::get_if<RoundedRectDraw>(&reference.draws[3]);
  if (!stroke || stroke->fill_enabled || !stroke->clip_stack.truncated ||
      !stroke->composition_stack.truncated) return false;
  constexpr auto bytes = 7 * sizeof(std::uint32_t) + 3 * sizeof(SolidRect) + 4 * sizeof(RoundedRectDraw);
  if (!RectStream::pack(source, ~std::size_t{0}) || RectStream::pack(source, bytes - 1)) return false;
  const auto stream = RectStream::pack(source, bytes);
  const auto written = lab::paint_stream::RectWriter::record(bytes, [](auto& w) { paint(w); });
  if (!stream || !written || stream->inline_bytes() != bytes || written->inline_bytes() != bytes) return false;
  source.clear();
  for (int i = 0; i < 7; ++i) source.fill_rect({}, {});
  for (const auto* saved : {&stream, &written, &written, &stream}) {
    Recording actual;
    (*saved)->replay(actual);
    if (actual.unexpected || actual.draws.size() != reference.draws.size()) return false;
    for (std::size_t i = 0; i < actual.draws.size(); ++i)
      if (!matches(reference.draws[i], actual.draws[i])) return false;
  }
  return true;
}

bool refused(const auto& insert) {
  PaintList list;
  list.fill_rect(box, red);
  insert(list);
  list.fill_rounded_rect(box, blue, radii);
  return !RectStream::pack(list, ~std::size_t{0});
}

bool exclusions() {
  const ImageAsset pixel{.id = {7}, .logical_size = {1, 1},
      .bitmap = {.width = 1, .height = 1, .stride = 4, .pixels = {0, 0, 255, 255}}};
  const auto program = EffectProgram::load(effect_test::package());
  return program && refused([](auto& p) { p.draw_box_shadow(box, {}); }) &&
      refused([](auto& p) { p.draw_backdrop_blur(box, radii, 2, red); }) &&
      refused([](auto& p) { p.fill_measured_text(box, red, {}); }) &&
      refused([](auto& p) { p.fill_text_selection(box, blue, {}); }) &&
      refused([](auto& p) { p.fill_text_caret(box, red, 1); }) &&
      refused([&](auto& p) { p.draw_effect(box, *program, {}, blue); }) &&
      refused([&](auto& p) { p.draw_image(box, describe_image_asset(pixel)); }) &&
      refused([&](auto& p) { p.upload_image(pixel); }) &&
      refused([&](auto& p) { p.invalidate_image(pixel.id); }) &&
      refused([](auto& p) { p.add_window_control_region(WindowControlArea::caption, box); });
}
} // namespace

int main() {
  const auto empty = RectStream::pack(PaintList{}, 0);
  if (!empty || empty->inline_bytes()) return 1;
  Recording frame;
  empty->replay(frame);
  if (frame.unexpected || !frame.draws.empty()) return 2;
  if (!mixed()) return 3;
  return exclusions() ? 0 : 4;
}
