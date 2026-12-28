#include "cgpui/markdown/workspace.hpp"
#include "cgpui/renderer/text/text_shape_cache.hpp"
#include "cgpui/ui/paint.hpp"

#include <chrono>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using Clock = std::chrono::steady_clock;
using Text = std::string_view;
constexpr std::size_t letters = 960;

Text backend_name(TextShapingBackend backend) {
  switch (backend) {
    case TextShapingBackend::harfbuzz: return "harfbuzz";
    case TextShapingBackend::directwrite: return "directwrite";
    case TextShapingBackend::core_text: return "core_text";
    case TextShapingBackend::deterministic_fallback: return "deterministic_fallback";
    default: return {};
  }
}

// Equal letter and style counts, not equal byte counts. The Arabic source
// fits the 3,840-byte window exactly. A literal slice would bypass rich shaping.
bool sample(bool latin) {
  const Text letter = latin ? "b" : "ب", replacement = latin ? "t" : "ت";
  const auto unit = letter.size();
  std::string source, label;
  for (std::size_t i = 0; i < letters / 2; ++i) {
    source.append(letter).append("**").append(letter).append("**");
    label.append(letter).append(letter);
  }
  const auto a = source.size() / 2 + unit + 2, b = a + unit;
  CHECK(source.size() <= 3840 && source.substr(a, unit) == letter);
  auto edited = source, changed = label;
  edited.replace(a, unit, replacement);
  changed.replace((letters / 2 + 1) * unit, unit, replacement);
  markdown::Workspace workspace;
  auto& editor = workspace.editor();
  CHECK(editor.reset(source));
  const auto revision = editor.revision();
  const auto theme = workbench_theme({.mode = SystemAppearanceMode::light});
  PaintList list;

  // Cold means a fresh Workspace and an empty thread shape cache, not a
  // cold OS font cache. Reverse the script order in a separate process.
  clear_text_shape_cache();
  for (Text phase : {"cold", "idle", "edit", "undo"}) {
    const bool edit = phase == "edit", undo = phase == "undo";
    const auto before = text_shape_cache_statistics();
    // Measure one CPU frame: clear prior commands, lay out both panes and
    // construct their PaintList. Edit also selects the middle bold letter
    // backwards and replaces it; undo restores that selection. No GPU.
    const auto start = Clock::now();
    if (edit) CHECK(editor.select(b, a) && editor.replace_visible(replacement));
    if (undo) CHECK(editor.undo());
    list.clear();
    CHECK(workspace.layout({{}, {1050, 280}}, {1}, theme));
    workspace.paint(list, theme);
    const auto stop = Clock::now();
    const auto after = text_shape_cache_statistics();

    // Verification, sampling the counters and reporting are outside the timer.
    const auto& raw = edit ? edited : source;
    const auto& visible = edit ? changed : label;
    CHECK(editor.document().source() == raw && editor.revision() == revision + edit + 2 * undo);
    CHECK(editor.can_undo() == edit && editor.can_redo() == undo);
    CHECK(editor.history_bytes() == (edit || undo ? 2 * unit : 0));
    if (edit || undo) CHECK(editor.anchor() == b && editor.head() == (undo ? a : b));
    CHECK(!workspace.source_window() && workspace.visible_lines() == 1);
    CHECK(workspace.projected_lines() == (phase == "idle" ? 0U : 1U));
    const TextPaint* preview = nullptr;
    bool original = false;
    for (const auto& c : list.commands()) {
      if (c.kind != PaintCommandKind::text) continue;
      if (c.text.content == raw) original = c.text.rich_text_runs.empty();
      if (c.text.content == visible) preview = &c.text;
    }
    CHECK(original && preview && !preview->glyphs.empty() && preview->rich_text_runs.size() == letters);
    for (std::size_t i = 0; i < letters; ++i) {
      const auto& run = preview->rich_text_runs[i];
      CHECK(run.byte_start == i * unit && run.byte_end == (i + 1) * unit);
      CHECK(i % 2 ? run.attributes.font_weight == font_weight_bold : !run.attributes.font_weight);
    }
    const auto backend = preview->glyphs.front().key.shaping_backend;
    CHECK(!backend_name(backend).empty());
    for (const auto& glyph : preview->glyphs) CHECK(glyph.key.shaping_backend == backend);
    const auto lookups = after.lookup_count - before.lookup_count;
    const auto misses = after.miss_count - before.miss_count;
    CHECK(lookups == misses + (after.hit_count - before.hit_count));
    std::cout << "joining.cost script=" << (latin ? "latin" : "arabic") << " phase=" << phase
              << " letters=" << letters << " bytes=" << raw.size() << " runs=" << preview->rich_text_runs.size()
              << " backend=" << backend_name(backend) << " glyphs=" << preview->glyphs.size()
              << " lookups=" << lookups << " misses=" << misses
              << " evictions=" << after.eviction_count - before.eviction_count
              << " us=" << std::chrono::duration_cast<std::chrono::microseconds>(stop - start).count() << '\n';
  }
  return true;
}
} // namespace

int main(int argc, char** argv) {
  if (argc > 2 || (argc == 2 && Text(argv[1]) != "--latin-first")) return 2;
  const bool latin = argc == 2;
  return sample(latin) && sample(!latin) ? 0 : 1;
}
