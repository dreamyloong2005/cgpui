#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Text = std::string_view;
  constexpr KeyboardModifiers ctrl{.control = true};
  constexpr std::size_t limit = 3840;
  constexpr Text cluster = "👩🏽‍💻";
  std::string original = "**start** ";
  for (int i = 0; i < 640; ++i) original += "海👩🏽‍💻e\u0301";
  original += " **end**";
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  CHECK(e.reset(original));
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    win.draw_frame();
  };
  const auto panes = [&](Text raw, Text rich) {
    const auto frame = observer.latest(win);
    if (!frame) return false;
    const auto source = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto preview = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    return source != frame->nodes.end() && preview != frame->nodes.end() &&
           source->value == raw && preview->value == rich;
  };
  // Infer the slice from the IME placement, not a particular centering
  // policy. Its endpoints must also be legal document caret positions.
  std::size_t begin = 0, end = 0;
  const auto window = [&](bool allow_empty = false) {
    std::optional<ImeTextInputPlacement> ime;
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      ime = cx.platform_window.state().ime_text_input_placement;
    });
    const auto row = d.line_at(e.head());
    const auto base = d.line_start(row);
    if (!ime || ime->byte_offset > e.head() - base) return false;
    const auto& slice = ime->surrounding_text;
    begin = e.head() - base - ime->byte_offset;
    end = begin + slice.size();
    if ((!allow_empty && slice.empty()) || slice.size() > limit || e.head() > base + end ||
        ime->selection_anchor != std::clamp(e.anchor(), base + begin, base + end) - base - begin ||
        d.line(row).substr(begin, slice.size()) != slice) return false;
    markdown::Editor check;
    if (!check.reset(d.line(row)) || !check.select(begin, end)) return false;
    const auto expected = "Line " + std::to_string(row + 1) + " of " + std::to_string(d.line_count()) +
        " [source bytes " + std::to_string(begin) + ".." + std::to_string(end) + "]: " + slice;
    return panes(expected, expected);
  };
  win.draw_frame();
  CHECK(!w.preview_active() && window() && !begin);
  const auto first_end = end;
  CHECK(e.select(first_end, first_end));
  key(39); // Move beyond the old slice without first redrawing.
  CHECK(e.head() > first_end && window() && end > first_end);
  key(117);
  CHECK(w.preview_active() && window());
  key(35);
  CHECK(e.head() == original.size() && window() && end == original.size());
  const auto last_begin = begin;
  CHECK(e.select(last_begin, last_begin));
  key(37);
  CHECK(e.head() < last_begin && window() && begin < last_begin);
  key(36);
  CHECK(!e.head() && window() && !begin);

  const auto middle = original.find(cluster, original.size() / 2);
  CHECK(e.select(middle, middle));
  key(39);
  CHECK(e.head() == middle + cluster.size() && window());
  key(8);
  CHECK(d.source() == std::string(original).erase(middle, cluster.size()) && window());
  key('Z', ctrl);
  CHECK(d.source() == original && !e.can_undo());
  const auto reverse = [&] { return e.anchor() == original.size() && e.head() == middle; };
  CHECK(e.select(original.size(), middle));
  win.draw_frame();
  CHECK(window() && begin > 0 && end < e.anchor());
  key('C', ctrl);
  CHECK(app.read_from_clipboard() == original.substr(middle));
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "chao"}));
  key(35);
  key(117);
  CHECK(w.composing() && w.preview_active() && reverse() && window());
  key(27);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "迟"}));
  CHECK(!w.composing() && d.source() == original && reverse() && !e.can_undo());
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "chao"}));
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "潮"}));
  win.draw_frame();
  CHECK(d.source() == original.substr(0, middle) + "潮" && e.head() == middle + 3 && window());
  key(117);
  key('Z', ctrl);
  CHECK(!w.preview_active() && d.source() == original && reverse() && window() && !e.can_undo());

  // Announce line-relative byte ranges even with a nonzero document offset.
  CHECK(e.reset("# 港湾\r\n" + original + "\nlast"));
  key(40);
  CHECK(e.head() == d.line_start(1) && window() && !begin);
  key(35, {.shift = true});
  CHECK(e.anchor() == d.line_start(1) && window() && end == original.size());
  key(40);
  CHECK(panes("Line 3 of 3: last", "Line 3 of 3: last"));
  key(36);
  key(38);
  CHECK(e.head() == d.line_start(1) && window() && !begin);

  // Exactly at the cap inline projection remains active. One byte over
  // switches to the literal window, and undo restores the rich projection.
  const std::string pad(limit - 7, 'a');
  const auto exact = pad + "**海**";
  CHECK(e.reset(exact));
  key(35);
  CHECK(panes("Line 1 of 1: " + exact, "Line 1 of 1: " + pad + "海"));
  CHECK(win.dispatch_platform_event(TextInput{.text = "!"}));
  win.draw_frame();
  CHECK(d.source() == exact + "!" && window());
  key('Z', ctrl);
  CHECK(d.source() == exact && panes("Line 1 of 1: " + exact, "Line 1 of 1: " + pad + "海"));

  // A single oversized grapheme cannot be represented by a partial slice.
  std::string giant = "a";
  for (int i = 0; i < 2000; ++i) giant += "\u0301";
  CHECK(e.reset(giant));
  win.draw_frame();
  CHECK(window(true) && !begin && !end);
  key(39);
  CHECK(e.head() == giant.size() && window(true) && begin == end);
  key(8);
  CHECK(d.source().empty());
  key('Z', ctrl);
  CHECK(d.source() == giant && window(true));
  return 0;
}
