#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/platform_window.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
bool near_x(float a, float b) { return std::abs(a - b) < .1F; }

// The off-slice RLO puts each logical insertion point at the right edge
// of its glyph. Read actual paint advances, not the text layout helpers.
bool inspect(const PaintList& list, const ImeTextInputPlacement* ime, bool rich,
             std::string_view label, std::size_t at, std::size_t cursor) {
  const bool composing = cursor != 0;
  const TextPaint* text = nullptr;
  const TextSelectionPaint* selection = nullptr;
  const TextCaretPaint* caret = nullptr;
  for (const auto& cmd : list.commands()) {
    if (!cmd.clip_rect || (cmd.clip_rect->origin.x > 640) != rich) continue;
    if (cmd.kind == PaintCommandKind::text && cmd.text.content == label) {
      CHECK(!text);
      text = &cmd.text;
    } else if (cmd.kind == PaintCommandKind::text_selection) {
      CHECK(!selection);
      selection = &cmd.text_selection;
    } else if (cmd.kind == PaintCommandKind::text_caret) {
      CHECK(!caret);
      caret = &cmd.text_caret;
    }
  }
  CHECK(text && selection && text->lines.size() == 1 && text->glyphs.size() == label.size());
  CHECK(at && at + 7 < label.size());
  std::array<float, 7> edge{};
  for (std::size_t i = 0; i < edge.size(); ++i) {
    const auto& g = text->glyphs[at + i];
    CHECK(g.advance > 0 && g.key.byte_offset == at + i && g.key.text == label.substr(at + i, 1));
    edge[i] = g.origin.x + g.advance;
    CHECK(near_x(edge[i], text->glyphs[at + i - 1].origin.x));
  }
  const std::size_t a = composing ? 1 : 0, b = composing ? cursor : 3;
  CHECK(!selection->range.collapsed && selection->range.start == at + a && selection->range.end == at + b);
  CHECK(near_x(selection->rect.origin.x, edge[b]) && near_x(selection->rect.size.width, edge[a] - edge[b]));
  CHECK(bool(ime) == bool(caret));
  if (ime) {
    CHECK(caret->byte_offset == at + cursor && near_x(caret->rect.origin.x, edge[cursor]));
    CHECK(near_x(ime->rect.origin.x, edge[0]) && near_x(ime->rect.origin.y, caret->rect.origin.y));
    CHECK(ime->candidate_rect && near_x(ime->candidate_rect->origin.x, edge[cursor]));
    CHECK(near_x(ime->candidate_rect->origin.y, caret->rect.origin.y));
  }
  // The two clauses are logically ordered but the selected (thick) one
  // lies on the left. Each omits one physical pixel at its right edge.
  const float gap = 1.0F / list.scale().value;
  float thin = 0, thick = 0;
  for (const auto& cmd : list.commands()) {
    if (cmd.kind != PaintCommandKind::solid_rect || !cmd.clip_rect ||
        (cmd.clip_rect->origin.x > 640) != rich) continue;
    const auto& r = cmd.solid_rect.rect;
    const auto right = r.origin.x + r.size.width + gap;
    if (near_x(r.origin.x, edge[2]) && near_x(right, edge[0])) thin = r.size.height;
    if (near_x(r.origin.x, edge[6]) && near_x(right, edge[2])) thick = r.size.height;
  }
  if (composing) CHECK(thin >= gap && near_x(thick, 2 * thin));
  else CHECK(!thin && !thick);
  return true;
}

bool exercise(bool rich) {
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const std::string pad(4096, 'W');
  const auto source = "# Test\r\n\u202e" + pad + "123" + pad + "\u202c";
  const auto mid = source.find("123");
  // Leave room to the right before selecting backwards in the RTL line.
  CHECK(e.reset(source) && e.select(mid - 16, mid - 16));
  auto win = app.open_window(WindowOptions{}.size(1280, 680), std::move(scene));
  PaintList list;
  std::optional<ImeTextInputPlacement> ime;
  const auto draw = [&] {
    win.draw_frame();
    list.clear();
    win.window().with_context([&](const WindowRuntimeContext& cx) {
      ime = cx.platform_window.state().ime_text_input_placement;
      list.set_scale(cx.scale);
      w.paint(list, workbench_theme(cx.runtime.system_appearance()));
    });
  };
  draw();
  if (rich) win.dispatch_keystroke({.key_code = 117}); // F6
  CHECK(e.select(mid + 3, mid));
  draw();
  const auto slice = w.source_window();
  CHECK(slice && slice->begin > 3 && slice->end < slice->line_bytes - 3 && slice->end - slice->begin <= 3840);
  const auto start = e.document().line_start(1) + slice->begin;
  const auto bytes = source.substr(start, slice->end - slice->begin);
  const auto at = mid - start;
  CHECK(bytes.find("123") == at && at != bytes.npos);
  ImeComposition update{.text = "758432", .preedit_cursor_begin = 1, .preedit_cursor_end = 4};
  CHECK(append_ime_preedit_style(update, {.byte_length = 2, .clause = ImeClauseStyle::converted}));
  CHECK(append_ime_preedit_style(update, {.byte_offset = 2, .byte_length = 4,
                                          .clause = ImeClauseStyle::selected_converted}));
  const auto draft = std::string(bytes).replace(at, 3, update.text);
  const auto verify = [&](std::size_t cursor) {
    CHECK(w.preview_active() == rich && w.composing() == bool(cursor) && !e.can_undo());
    CHECK(e.document().source() == source && e.anchor() == mid + 3 && e.head() == mid);
    CHECK(ime && ime->surrounding_text == bytes && ime->byte_offset == at && ime->selection_anchor == at + 3);
    CHECK(inspect(list, &*ime, rich, cursor ? draft : bytes, at, cursor));
    CHECK(inspect(list, nullptr, !rich, bytes, at, 0));
    return true;
  };
  CHECK(win.dispatch_platform_event(update));
  draw();
  CHECK(verify(4));
  const auto start_x = ime->rect.origin.x, candidate_x = ime->candidate_rect->origin.x;
  // Only the internal cursor changes: do not suppress the platform update.
  update.preedit_cursor_end = 5;
  CHECK(win.dispatch_platform_event(update));
  draw();
  CHECK(verify(5));
  CHECK(near_x(ime->rect.origin.x, start_x) && ime->candidate_rect->origin.x < candidate_x);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  draw();
  CHECK(verify(0));
  CHECK(win.dispatch_platform_event(update));
  draw();
  CHECK(verify(5));
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "93"}));
  draw();
  CHECK(!w.composing() && e.document().source() == std::string(source).replace(mid, 3, "93"));
  CHECK(e.anchor() == mid + 2 && e.head() == mid + 2 && e.undo());
  draw();
  // Undo may recenter the literal slice on the restored head.
  CHECK(!e.can_undo() && e.document().source() == source && e.anchor() == mid + 3 && e.head() == mid);
  const auto restored = w.source_window();
  CHECK(restored && ime && ime->surrounding_text == e.document().line(1).substr(
      restored->begin, restored->end - restored->begin));
  CHECK(e.document().line_start(1) + restored->begin + ime->byte_offset == mid);
  return true;
}
} // namespace

int main() {
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    for (bool rich : {false, true}) if (!exercise(rich)) {
      std::cerr << "backend=" << int(backend) << " rich=" << rich << '\n';
      return 1;
    }
  }
  return 0;
}
