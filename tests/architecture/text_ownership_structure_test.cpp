#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

namespace {
std::string read(const std::filesystem::path& path) {
  std::ifstream stream(path);
  return {std::istreambuf_iterator<char>(stream), {}};
}
int fail(const std::filesystem::path& path, const char* reason) {
  std::cerr << path.generic_string() << ": " << reason << '\n';
  return 1;
}
} // namespace

int main() {
  namespace fs = std::filesystem;
  const fs::path root{CGPUI_SOURCE_ROOT};
  for (const auto* directory : {"include/cgpui/core", "include/cgpui/platform",
           "include/cgpui/renderer", "src/platform", "src/renderer"}) {
    for (const auto& entry : fs::recursive_directory_iterator(root / directory)) {
      const auto extension = entry.path().extension();
      if (!entry.is_regular_file() ||
          (extension != ".hpp" && extension != ".cpp" && extension != ".mm")) continue;
      if (read(entry.path()).find("\"cgpui/ui/") != std::string::npos) {
        return fail(entry.path(), "lower layers must not include UI compatibility headers");
      }
    }
  }
  const std::array leaves{
      "text_font_defaults", "text_shape", "text_shaping_backend", "text_glyphs",
      "text_measurement", "text_paragraph_layout", "text_wrapping", "text_hit_testing",
      "text_shape_cache", "text_glyph_rasterizer", "text_layout", "text_rich_text",
      "text_rich_text_inline_image", "text_visual", "text_visual_lines", "text_bidi_window", "text_bidi_navigation"};
  for (const auto* name : leaves) {
    const std::string file = std::string{name} + ".hpp";
    const auto owner = root / "include/cgpui/renderer/text" / file;
    const auto facade = root / "include/cgpui/ui" / file;
    const auto source = read(facade);
    if (read(owner).empty() || source.find("cgpui/renderer/text/" + file) == std::string::npos ||
        std::count(source.begin(), source.end(), '\n') > 5) {
      return fail(facade, "compatibility headers must remain thin and reach the owning leaf");
    }
  }
  for (const auto& entry : fs::directory_iterator(root / "src/renderer/text")) {
    if (fs::exists(root / "src/ui" / entry.path().filename())) {
      return fail(entry.path(), "text implementations must have one physical owner");
    }
  }
  for (const auto* package : {"platform", "renderer"}) {
    const auto path = root / "packages" / package / "mcpp.toml";
    if (read(path).find("../../src/ui/") != std::string::npos) {
      return fail(path, "lower packages must compile sources from their owning modules");
    }
  }
  if (read(root / "packages/ui/mcpp.toml").find("!../../src/ui/text") != std::string::npos ||
      !fs::is_regular_file(root / "src/platform/font_database.cpp") ||
      fs::exists(root / "src/ui/text_font.cpp")) return 1;
  const std::array budgets{
      std::pair{"renderer/text/text_visual.hpp", 50},
      std::pair{"renderer/text/text_visual_lines.hpp", 32},
      std::pair{"renderer/text/text_bidi_window.hpp", 40},
      std::pair{"renderer/text/text_bidi_navigation.hpp", 45},
      std::pair{"core/font.hpp", 70}, std::pair{"core/font_face.hpp", 55},
      std::pair{"core/paint_values.hpp", 60}, std::pair{"core/pixel_scale.hpp", 75},
      std::pair{"platform/font_database.hpp", 90}};
  for (const auto& [path, budget] : budgets) {
    const auto source = read(root / "include/cgpui" / path);
    if (source.empty() || std::count(source.begin(), source.end(), '\n') > budget) {
      return fail(path, "shared text/value leaves must stay focused");
    }
  }
  const auto renderer = root / "src/renderer/text";
  for (const auto& [file, budget] : std::array{
      std::pair{"text_visual_internal.hpp", 55}, std::pair{"text_visual.cpp", 110},
      std::pair{"text_visual_caret.cpp", 125},
      std::pair{"text_visual_stops_internal.hpp", 85}, std::pair{"text_bidi_navigation.cpp", 115},
      std::pair{"text_visual_lines.cpp", 85},
      std::pair{"text_visual_glyphs.cpp", 90}, std::pair{"text_bidi_internal.hpp", 25},
      std::pair{"text_bidi_brackets_internal.hpp", 28}, std::pair{"text_bidi_brackets.cpp", 105},
      std::pair{"text_bidi_shaping_internal.hpp", 25}, std::pair{"text_bidi_shaping.cpp", 45},
      std::pair{"text_bidi_columns_internal.hpp", 35},
      std::pair{"text_bidi_window.cpp", 110},
      std::pair{"text_bidi_display.cpp", 65}, std::pair{"text_grapheme_cursor_internal.hpp", 35},
      std::pair{"text_bidi_explicit_internal.hpp", 40}, std::pair{"text_bidi_explicit.cpp", 155},
      std::pair{"text_bidi_sequence.cpp", 80},
      std::pair{"text_bracket_data_internal.hpp", 90},
      std::pair{"text_bidi_levels.cpp", 150}, std::pair{"text_bidi_data_internal.hpp", 220}}) {
    const auto source = read(renderer / file);
    if (source.empty() || std::count(source.begin(), source.end(), '\n') > budget ||
        source.contains("markdown/") || source.contains("IDWrite"))
      return fail(file, "keep visual geometry portable and bounded");
    if (std::string_view(file).ends_with(".cpp") && !read(root / "packages/renderer/mcpp.toml").contains(file))
      return fail(file, "register renderer text modules explicitly");
  }
  for (const auto* file : {"text_hit_testing.cpp", "text_visual_glyphs.cpp", "text_visual.cpp",
                           "text_visual_caret.cpp"}) {
    if (!read(renderer / file).contains("visit_visual_columns("))
      return fail(file, "paint, hit testing and selection must use one visual order");
  }
  const auto tests = read(root / "tests/renderer/mcpp.toml");
  const auto window = read(renderer / "text_bidi_window.cpp");
  const auto display = read(renderer / "text_bidi_display.cpp");
  if (!display.contains("max_paragraph_bytes") || !display.contains("detail::GraphemeCursor") ||
      !display.contains("detail::bidi_display_levels(") || !display.contains("utf8::valid(") ||
      display.contains("measure_text(") || display.contains("append(") ||
      !tests.contains("text_bidi_display_test.cpp"))
    return fail(renderer, "resolve replacement seams without shaping or assembling the entire paragraph");
  if (!window.contains("detail::bidi_levels(") || !window.contains("text_grapheme_ends(paragraph)") ||
      !window.contains("max_paragraph_bytes") || !window.contains("detail::append_rich_piece(") ||
      window.contains("shape_text(paragraph") || window.contains("measure_text(paragraph") ||
      window.contains("segment_text_graphemes(paragraph") || window.contains("TextMeasurementCache") ||
      !tests.contains("text_bidi_window_test.cpp") ||
      !read(root / "tests/header_cleanliness/mcpp.toml").contains("text_bidi_window_header_cleanliness.cpp") ||
      !read(root / "scripts/ci/architecture-header-targets.txt").contains("text_bidi_window_header_cleanliness.cpp"))
    return fail(renderer, "bound paragraph resolution and shape only local window bytes");
  const auto lines = read(renderer / "text_visual_lines.cpp");
  if (!lines.contains("text_visual_caret_x(") || !lines.contains("text_visual_line_edge(") ||
      lines.contains("measure_text(") || lines.contains("wrap_text_measurement(") ||
      !tests.contains("text_visual_lines_test.cpp") ||
      !read(root / "tests/header_cleanliness/mcpp.toml").contains("text_visual_lines_header_cleanliness.cpp") ||
      !read(root / "scripts/ci/architecture-header-targets.txt").contains("text_visual_lines_header_cleanliness.cpp"))
    return fail(renderer, "reuse line geometry and preserve wrap-boundary affinity");
  const auto caret = read(renderer / "text_visual_caret.cpp");
  const auto navigation = read(renderer / "text_bidi_navigation.cpp");
  for (auto token : {"text_grapheme_ends(", "detail::bidi_levels(", "detail::text_direction_control(",
                     "detail::reorder_visual_spans(", "detail::visit_visual_indices(", "max_paragraph_bytes",
                     "detail::Coincident", "positions_", "utf8::valid("})
    if (!navigation.contains(token)) return fail(renderer, "index the bounded paragraph in shared visual order");
  for (auto token : {"shape_text(", "measure_text(", "segment_text_graphemes(", "TextMeasurement", "std::reverse("})
    if (navigation.contains(token)) return fail(renderer, "do not reshape or duplicate L2 for navigation");
  if (!caret.contains("detail::Coincident") || !read(renderer / "text_visual.cpp").contains("reorder_visual_spans(spans)") ||
      !read(renderer / "text_visual_internal.hpp").contains("visit_visual_indices(visual_spans(") ||
      !tests.contains("text_bidi_navigation_test.cpp") ||
      !read(root / "tests/header_cleanliness/mcpp.toml").contains("text_bidi_navigation_header_cleanliness.cpp") ||
      !read(root / "scripts/ci/architecture-header-targets.txt").contains("text_bidi_navigation_header_cleanliness.cpp"))
    return fail(renderer, "measured and indexed carets must share ordering and coincident stops");
  if (!read(root / "include/cgpui/renderer/text/text_hit_testing.hpp").contains("TextCaretAffinity affinity") ||
      !read(root / "include/cgpui/renderer/text/text_visual.hpp").contains("struct TextVisualCaret") ||
      !caret.contains("text_visual_step(") || !caret.contains("text_visual_line_edge(") ||
      caret.contains("measure_text(") || caret.contains("shape_text(") || caret.contains("wrap_text_measurement(") ||
      !tests.contains("text_visual_caret_test.cpp"))
    return fail(renderer, "visual navigation uses measured line columns without reshaping or rewrapping");
  const auto levels = read(renderer / "text_bidi_levels.cpp");
  const auto explicit_runs = read(renderer / "text_bidi_explicit.cpp");
  if (!levels.contains("explicit_bidi_levels(") || !levels.contains("resolve_bidi_sequence(") ||
      !explicit_runs.contains("resolve_isolate_directions(") ||
      !explicit_runs.contains("resolve_bidi_sequence(") || explicit_runs.contains("resolve_bidi_brackets(") ||
      !read(renderer / "text_bidi_sequence.cpp").contains("resolve_bidi_brackets(") ||
      !read(renderer / "text_bidi_brackets.cpp").contains("text_bracket_data_internal.hpp") ||
      !read(renderer / "text_rich_measurement.cpp").contains("bidi_shape_spans(") ||
      !read(renderer / "text_shaping_harfbuzz.cpp").contains("bidi_shape_spans(") ||
      !read(renderer / "text_dwrite_analysis_win32.cpp").contains("bidi_shape_spans(") ||
      !read(renderer / "text_bidi_shaping.cpp").contains("bidi_levels(") ||
      !read(renderer / "text_bidi_shaping.cpp").contains("text_grapheme_ends(") ||
      read(renderer / "text_bidi_shaping.cpp").contains("segment_text_graphemes(") ||
      !read(renderer / "text_shape_cache.cpp").contains("a.fixed_direction == b.fixed_direction") ||
      !read(renderer / "text_rich_joining.cpp").contains(".fixed_direction = direction.has_value()") ||
      read(renderer / "text_visual_glyphs.cpp").contains("text_bracket_data") ||
      !read(root / "scripts/dev/generate_text_brackets.py").contains("BidiBrackets.txt") ||
      !read(root / "scripts/dev/check_text_bidi.py").contains("BidiCharacterTest.txt") ||
      !read(root / "tests/renderer/text_bidi_brackets_test.cpp").contains("visit_visual_columns(") ||
      !tests.contains("text_bidi_brackets_test.cpp") || !tests.contains("text_bidi_mirror_test.cpp"))
    return fail(renderer, "pair in paragraph order before visual placement; preserve Unicode test coverage");
  const auto controls = read(root / "src/core/text_direction_controls_internal.hpp");
  if (!controls.contains("constexpr bool text_direction_control(") || controls.contains("#include") ||
      !read(root / "src/ui/text_grapheme.cpp").contains("text_direction_control(") ||
      !read(renderer / "text_measurement_grapheme.cpp").contains("text_direction_control(") ||
      !read(root / "scripts/dev/check_text_bidi_scalars.py").contains("BidiTest.txt") ||
      !tests.contains("text_bidi_scalars_test.cpp") ||
      !read(root / "tests/renderer/text_bidi_scalars_test.cpp").contains("visit_visual_columns(") ||
      !read(root / "tests/ui/mcpp.toml").contains("text_bidi_controls_test.cpp"))
    return fail(renderer, "keep bidi control boundaries shared and cover scalar and editor projections");
  if (!read(root / "src/ui/text_selection_paint_geometry.cpp").contains("text_visual_ranges(") ||
      !read(root / "src/ui/paint_text_decorations.cpp").contains("order[index]") ||
      !read(root / "tests/header_cleanliness/mcpp.toml").contains("text_visual_header_cleanliness.cpp") ||
      !read(root / "scripts/ci/architecture-header-targets.txt").contains("text_visual_header_cleanliness.cpp") ||
      !read(root / "tests/ui/mcpp.toml").contains("text_bidi_visual_test.cpp") ||
      !read(root / "tests/renderer/mcpp.toml").contains("text_bidi_levels_test.cpp") ||
      !read(root / "scripts/dev/generate_text_bidi.py").contains("DerivedBidiClass.txt") ||
      !read(root / "docs/licenses/Unicode-3.0.txt").contains("UNICODE LICENSE"))
    return fail(renderer, "missing bidi geometry contract, tests or data attribution");
  return 0;
}
