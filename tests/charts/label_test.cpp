#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::charts;

struct Host final : View {
  explicit Host(Chart& target) : chart(target) {}
  Chart& chart;
  void paint(PaintList&, Size) override {}
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx) override {
    return chart.handle_event(event, cx);
  }
};

constexpr std::string_view unit = "\u0860\u0732\u0741";
constexpr std::string_view emoji = "👍🏽";

bool index_order(const PaintCommand& cmd, Rect title) {
  const auto& number = cmd.text;
  CHECK(number.content == "#12" && number.lines.size() == 1 && cmd.clip_rect);
  const auto cell = *cmd.clip_rect;
  CHECK(cell.origin.y == title.origin.y && cell.size.height == title.size.height);
  CHECK(cell.origin.x > title.origin.x + title.size.width && number.lines[0].size.width <= cell.size.width);
  CHECK(std::abs(cell.origin.x + cell.size.width - title.origin.x - 192) < .01F);
  CHECK(number.glyphs.size() == 3);
  for (std::size_t i = 0; i < 3; ++i) {
    const auto& g = number.glyphs[i];
    CHECK(g.key.byte_offset == i && g.key.byte_length == 1);
    CHECK(g.origin.x >= cell.origin.x && g.origin.x + g.advance <= cell.origin.x + cell.size.width + .01F);
    if (i) CHECK(number.glyphs[i - 1].device_origin.x < g.device_origin.x);
  }
  return true;
}

bool exercise(const std::string& name, std::string_view expected, DpiScale scale,
              std::string_view repeated = {}) {
  Series points;
  std::array<Sample, 25> samples{};
  for (std::size_t i = 0; i < samples.size(); ++i) samples[i] = {double(i), i == 12 ? 2.0 : 1.0};
  CHECK(points.append(samples));
  Chart chart({11});
  CHECK(chart.add(points, name, {1, 0, 0}));
  for (const char* label : {"A", "B", "C"})
    CHECK(chart.add(points, label, {0, 1, 0}, Kind::line, false));
  // The minimum chart width with four traces leaves 43 units per legend name.
  constexpr Rect bounds{{12, 17}, {340, 200}};
  CHECK(chart.layout(bounds, scale));
  TestApp app;
  auto window = app.open_window(WindowOptions{}.size(400, 250), std::make_unique<Host>(chart));
  window.draw_frame();
  const auto plot = chart.plot();
  window.dispatch_pointer_move({plot.origin.x + plot.size.width / 2, plot.origin.y + 5});
  CHECK(chart.hover() && chart.hover()->index == 12);
  WidgetTreeBuilder builder(Size{400, 250});
  chart.append_elements(builder, builder.root());
  const auto nodes = builder.finish()->accessibility_snapshot().nodes;
  CHECK(std::ranges::any_of(nodes, [&](const auto& n) {
    return n.role == AccessibilityRole::button && n.name == name && n.patterns.invokable;
  }));
  CHECK(std::ranges::any_of(nodes, [&](const auto& n) { return n.name == "Chart" && n.value.contains(name); }));

  PaintList list;
  list.set_scale(scale);
  chart.paint(list, workbench_theme({}));
  bool legend = false, index = false;
  std::optional<Rect> title;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != PaintCommandKind::text) continue;
    const auto& text = cmd.text;
    if (text.content == "#12") {
      CHECK(!index && title && index_order(cmd, *title));
      index = true;
      continue;
    }
    const bool tooltip = text.font_size == 12 && !title;
    if (!tooltip && (text.font_size != 13 || legend)) continue;
    CHECK(text.lines.size() == 1 && cmd.clip_rect);
    const auto clip = *cmd.clip_rect;
    CHECK(clip.origin.x == text.bounds.origin.x && clip.origin.y == text.bounds.origin.y);
    CHECK(tooltip ? clip.size.width > 0 && clip.size.width < 192 : clip.size.width == 43);
    CHECK(clip.size.height == (tooltip ? 19 : 21));
    CHECK(text.lines[0].size.width <= clip.size.width && text.scale.value == scale.value);
    std::string_view visible(text.content);
    if (!repeated.empty()) {
      CHECK(visible.starts_with(repeated) && visible.ends_with("…"));
      visible.remove_suffix(std::string_view("…").size());
      CHECK(name.starts_with(visible) && visible.size() % repeated.size() == 0);
    } else CHECK(visible == expected);
    if (tooltip) title = clip;
    else legend = true;
  }
  CHECK(legend && title && index);
  list.fill_rect(bounds, {});
  CHECK(!list.commands().back().clip_rect);
  return true;
}
} // namespace

int main() {
  std::string long_name, long_emoji, oversized_cluster = "Z", prefix_cut = "AB";
  for (int i = 0; i < 400; ++i) {
    long_name += unit;
    long_emoji += emoji;
    oversized_cluster += "\u0732";
  }
  // The last Prepend ends at byte 512. Keep the preceding ASCII label,
  // not a partial chain of prepends without its following letter.
  for (int i = 0; i < 255; ++i) prefix_cut += "\u070f";
  prefix_cut += unit;
  // 508 bytes with little advance: only the base fits the byte budget.
  std::string padded = "A";
  for (int i = 0; i < 169; ++i) padded += "\u200e";
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (float scale : {1.F, 1.5F, 2.F}) {
      if (!exercise("CPU", "CPU", {scale}) ||
          !exercise("\u0860", "\u0860", {scale}) ||
          !exercise("\u202eX\u0860", "\u202eX\u0860", {scale}) ||
          !exercise("A\r\nB\nC", "A…", {scale}) ||
          !exercise(long_name, {}, {scale}, unit) ||
          !exercise(long_emoji, {}, {scale}, emoji) ||
          !exercise(padded + "👍🏽", padded + "…", {scale}) ||
          !exercise(padded + "👍a🏽", padded + "👍…", {scale}) ||
          !exercise(oversized_cluster, "…", {scale}) ||
          !exercise(prefix_cut, "AB…", {scale})) return 1;
    }
  }
  return 0;
}
