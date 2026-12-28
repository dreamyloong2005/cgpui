#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

std::string read(const std::string& path) {
  const char* root = CGPUI_SOURCE_ROOT;
  std::ifstream stream(std::filesystem::path(root ? root : ".") / path);
  if (!stream) throw std::runtime_error("missing focused module: " + path);
  return {std::istreambuf_iterator<char>(stream), {}};
}

void require(bool value, const std::string& message) {
  if (!value) throw std::runtime_error(message);
}

bool has(const std::string& source, std::string_view text) {
  return source.find(text) != std::string::npos;
}

std::size_t lines(const std::string& source) {
  return static_cast<std::size_t>(std::count(source.begin(), source.end(), '\n')) + 1U;
}

// Line limits for every module the native shaping capability owns.
const std::vector<std::pair<std::string, std::size_t>> limits{
    {"src/core/text_marks_internal.hpp", 30},
    {"src/core/text_prepend_internal.hpp", 40},
    {"tests/ui/text_prepend_test.cpp", 85},
    {"src/core/text_mark_ranges_internal.hpp", 30},
    {"src/renderer/text/text_cursive_internal.hpp", 35},
    {"tests/ui/text_cursive_columns_test.cpp", 135},
    {"tests/renderer/text_cursive_raster_test.cpp", 125},
    {"include/cgpui/ui/style_font.hpp", 50},
    {"include/cgpui/renderer/text/text_shape_cache.hpp", 40},
    {"include/cgpui/renderer/text/text_font_defaults.hpp", 40},
    {"src/renderer/text/text_shaping_native.cpp", 240},
    {"src/renderer/text/text_shaping_native_internal.hpp", 90},
    {"src/renderer/text/text_shaping_unicode.cpp", 110},
    {"src/renderer/text/text_shape_cache.cpp", 230},
    {"src/renderer/text/text_shape_cache_internal.hpp", 30},
    {"src/renderer/text/text_shaping_dispatch.cpp", 70},
    {"src/renderer/text/text_shaping_directwrite.cpp", 240},
    {"src/renderer/text/text_dwrite_win32_internal.hpp", 110},
    {"src/renderer/text/text_dwrite_fonts_win32.cpp", 270},
    {"src/renderer/text/text_dwrite_collection_win32_internal.hpp", 45},
    {"src/renderer/text/text_dwrite_collection_win32.cpp", 105},
    {"src/renderer/text/text_dwrite_features_win32_internal.hpp", 45},
    {"src/renderer/text/text_dwrite_features_win32.cpp", 145},
    {"src/renderer/text/text_dwrite_joining_win32_internal.hpp", 45},
    {"src/renderer/text/text_dwrite_joining_win32.cpp", 125},
    {"tests/renderer/text_dwrite_features_test.cpp", 90},
    {"tests/renderer/text_dwrite_joining_test.cpp", 95},
    {"tests/renderer/text_dwrite_collection_fixture.cpp", 110},
    {"src/renderer/text/text_dwrite_analysis_win32.cpp", 220},
    {"src/renderer/text/text_glyph_id_raster_internal.hpp", 30},
    {"src/renderer/text/text_glyph_id_raster_win32.cpp", 120},
    {"src/renderer/text/text_glyph_paint_internal.hpp", 30},
    {"src/ui/paint_text_layout_internal.hpp", 20},
    {"src/ui/paint_text_layout.cpp", 55},
    {"src/ui/paint_text_decorations_internal.hpp", 20},
    {"src/ui/paint_text_decorations.cpp", 110},
    {"src/renderer/text/text_font_defaults.cpp", 70},
    {"src/renderer/text/text_measurement_grapheme.cpp", 210},
    {"src/renderer/text/text_rich_measurement.cpp", 130},
    {"src/renderer/text/text_rich_joining_internal.hpp", 25},
    {"src/renderer/text/text_rich_joining.cpp", 110},
    {"src/renderer/text/text_measurement_internal.hpp", 38},
    {"src/renderer/text/text_line_metrics.cpp", 90},
    {"src/renderer/text/text_shaping_harfbuzz.cpp", 270},
    {"src/renderer/text/text_font_file_linux.cpp", 55},
    {"src/renderer/text/text_font_file_linux_internal.hpp", 30},
    {"src/renderer/text/text_fontconfig_linux_internal.hpp", 50},
    {"src/renderer/text/text_fontconfig_faces_linux.cpp", 210},
    {"src/renderer/text/text_glyph_id_raster_freetype.cpp", 110},
    {"src/renderer/renderer_text_glyph_placement.cpp", 80},
    {"src/renderer/renderer_text_glyph_placement_internal.hpp", 40},
    {"src/renderer/text/text_shaping_coretext_macos.cpp", 200},
    {"src/renderer/text/text_coretext_fonts_macos.cpp", 230},
    {"src/renderer/text/text_coretext_macos_internal.hpp", 45},
    {"src/renderer/text/text_glyph_id_raster_coretext.cpp", 100},
};

} // namespace

int main() {
  try {
    for (const auto& [path, limit] : limits) {
      require(lines(read(path)) <= limit, path + " exceeds " + std::to_string(limit) + " lines");
    }
    for (const char* header : {"include/cgpui/core/font.hpp",
                               "include/cgpui/core/font_face.hpp",
                               "include/cgpui/ui/style_font.hpp",
                               "include/cgpui/renderer/text/text_shape_cache.hpp",
                               "include/cgpui/renderer/text/text_font_defaults.hpp",
                               "include/cgpui/renderer/text/text_shape.hpp",
                               "include/cgpui/renderer/text/text_glyphs.hpp",
                               "include/cgpui/platform/font_database.hpp"}) {
      const std::string source = read(header);
      require(!has(source, "<windows.h>") && !has(source, "dwrite") &&
                  !has(source, "IDWrite") && !has(source, "<hb") &&
                  !has(source, "FT_") && !has(source, "Fc"),
              std::string(header) + " leaks platform text types");
    }
    const std::string aggregate = read("include/cgpui/ui/text.hpp");
    require(has(aggregate, "text_shape_cache.hpp") && has(aggregate, "text_font_defaults.hpp") &&
                lines(aggregate) <= 40,
            "text aggregate must include the new leaves and stay thin");
    const std::string shaper = read("src/renderer/text/text_shaping_directwrite.cpp");
    const std::string analysis = read("src/renderer/text/text_dwrite_analysis_win32.cpp");
    const std::string fonts = read("src/renderer/text/text_dwrite_fonts_win32.cpp");
    const std::string raster = read("src/renderer/text/text_glyph_id_raster_win32.cpp");
    require(has(shaper, "GetGlyphs(") && has(shaper, "GetGlyphPlacements(") &&
                has(shaper, "NativeShapeBuilder") && !has(shaper, "MapCharacters"),
            "DirectWrite shaping must stay in its module and use the shared builder");
    require(has(analysis, "AnalyzeScript(") && has(analysis, "AnalyzeBidi(") &&
                has(analysis, "MapCharacters(") && !has(analysis, "GetGlyphs("),
            "itemization and font fallback belong to the analysis module");
    require(has(analysis, "analysis.prepare_sink()") && !has(analysis, "source.prepare_sink()") &&
                has(read("tests/renderer/mcpp.toml"), "text_dwrite_item_cost_test.cpp"),
            "font fallback must borrow the paragraph without a per-item analysis sink");
    require(has(fonts, "IDWriteLocalFontFileLoader") && has(fonts, "GetMetrics("),
            "face identity and metrics belong to the fonts module");
    const auto collection = read("src/renderer/text/text_dwrite_collection_win32.cpp");
    const auto typography = read("src/renderer/text/text_dwrite_features_win32.cpp");
    require(has(shaper, "DWriteFeatures features(") && !has(shaper, "0x0860") &&
                has(typography, "DWRITE_MAKE_OPENTYPE_TAG") && !has(typography, "GetGlyphs(") &&
                has(read("packages/renderer/mcpp.toml"), "text_dwrite_features_win32.cpp") &&
                has(read("tests/renderer/mcpp.toml"), "text_dwrite_features_test.cpp"),
            "DirectWrite feature ranges must be independent from glyph placement and font discovery");
    const auto context_buffer = read("src/renderer/text/text_dwrite_joining_win32.cpp");
    require(has(context_buffer, "DWriteCluster::join_placeholder(") &&
                has(shaper, "cluster.join_placeholder(") && has(shaper, "face.info.space_glyph_id") &&
                has(read("tests/renderer/text_dwrite_joining_test.cpp"), "placeholders()"),
            "joining placeholders must use cluster boundaries and the selected face's space glyph");
    require(has(context_buffer, "DWriteJoinBuffer::valid(") && has(context_buffer, "Join::transparent") &&
                !has(context_buffer, "GetGlyphs(") && !has(context_buffer, "add_glyph(") &&
                has(shaper, "joined->valid(") && has(shaper, "joined->original(") &&
                has(shaper, "joined->inserted(") && has(shaper, "slot, nullptr)") &&
                has(read("packages/renderer/mcpp.toml"), "text_dwrite_joining_win32.cpp") &&
                has(read("tests/renderer/mcpp.toml"), "text_dwrite_joining_test.cpp"),
            "joining context and original boundaries must be validated before committing a shaped segment");
    require(has(collection, "GetSystemFontCollection(") && has(collection, "clear_text_shape_cache(") &&
                !has(analysis, "GetSystemFontCollection(") && has(shaper, "dwrite_select_font(") &&
                has(read("packages/renderer/mcpp.toml"), "text_dwrite_collection_win32.cpp") &&
                has(read("tests/renderer/mcpp.toml"), "text_dwrite_collection_test.cpp") &&
                !has(collection, "CreateFontSetBuilder(") && !has(collection, "AddFontResource"),
            "choose a collection once per shape; keep fixture construction out of the renderer");
    require(has(raster, "CreateGlyphRunAnalysis(") && has(raster, "DWRITE_GLYPH_RUN") &&
                !has(raster, "CreateTextLayout"),
            "glyph-id rasterization must not re-lay out source text");
    const std::string harfbuzz = read("src/renderer/text/text_shaping_harfbuzz.cpp");
    const std::string fontconfig = read("src/renderer/text/text_fontconfig_faces_linux.cpp");
    const std::string freetype = read("src/renderer/text/text_glyph_id_raster_freetype.cpp");
    require(has(harfbuzz, "hb_shape(") && has(harfbuzz, "fontconfig_fallback_faces(") &&
                has(harfbuzz, "NativeShapeBuilder") && !has(harfbuzz, "FcFontSort"),
            "HarfBuzz shaping must use the fontconfig module and the shared builder");
    const auto snapshot = read("src/renderer/text/text_font_file_linux.cpp");
    require(has(harfbuzz, "read_font_snapshot(") && !has(harfbuzz, "istreambuf_iterator") &&
                has(snapshot, ".read(") && !has(snapshot, "hb_shape") && !has(snapshot, "FcFontSort") &&
                has(read("tests/renderer/mcpp.toml"), "font_file_snapshot_test.cpp") &&
                has(read("tests/renderer/font_file_snapshot_test.cpp"), "read_font_snapshot("),
            "Linux font file reads must stay separate from shaping and matching");
    require(has(fontconfig, "FcFontSort(") && has(fontconfig, "FcCharSetHasChar(") &&
                has(fontconfig, "FT_New_Face(") && !has(fontconfig, "hb_shape"),
            "fontconfig matching, coverage and FreeType faces belong to one module");
    require(has(freetype, "FT_Load_Glyph(") && has(freetype, "FT_Render_Glyph(") &&
                !has(freetype, "hb_shape"),
            "FreeType rasterizes by glyph id without reshaping");
    const std::string core_text = read("src/renderer/text/text_shaping_coretext_macos.cpp");
    const std::string core_text_fonts = read("src/renderer/text/text_coretext_fonts_macos.cpp");
    const std::string core_text_raster = read("src/renderer/text/text_glyph_id_raster_coretext.cpp");
    require(has(core_text, "CTLineCreateWithAttributedString(") &&
                has(core_text, "NativeShapeBuilder") && !has(core_text, "CTFontDrawGlyphs"),
            "Core Text shaping must use the shared builder and not rasterize");
    require(has(core_text_fonts, "core_text_register_face(") &&
                has(core_text_fonts, "kCTFontFeatureSettingsAttribute"),
            "Core Text face identity and features belong to the fonts module");
    require(has(core_text_raster, "CTFontDrawGlyphs(") &&
                !has(core_text_raster, "CTLineCreate"),
            "Core Text rasterizes by glyph id without reshaping");
    const std::string metal_text = read("src/renderer/metal/metal_text.mm");
    require(has(metal_text, "native_glyph_placement(") &&
                has(metal_text, "rasterize_text_glyph("),
            "Metal text must place native glyphs by glyph id");
    const std::string dispatch = read("src/renderer/text/text_shaping_dispatch.cpp");
    const auto paint_layout = read("src/ui/paint_text_layout.cpp");
    require(has(paint_layout, "wrap_text_measurement(") && has(paint_layout, "text_glyph_paint_metadata(") &&
                !has(paint_layout, "commands_") && has(read("tests/ui/mcpp.toml"), "paint_text_layout_test.cpp"),
            "text paint layout must not own command submission");
    for (const auto* path : {"src/ui/paint_text.cpp", "src/ui/paint_rich_text.cpp"}) {
      const auto paint = read(path);
      require(has(paint, "detail::layout_text_paint(") && !has(paint, "wrap_text_measurement("),
              "plain and rich commands must share text layout");
    }
    const auto decorations = read("src/ui/paint_text_decorations.cpp");
    const auto rich = read("src/renderer/text/text_rich_measurement.cpp");
    const auto joining = read("src/renderer/text/text_rich_joining.cpp");
    const auto marks = read("src/core/text_marks_internal.hpp");
    require(has(rich, "detail::append_rich_piece(") && has(joining, "find_cached_text_shape(") &&
                has(joining, "shape_and_cache_native_text(") && has(dispatch, "shape_and_cache_native_text(") &&
                has(joining, "builder.add_resolved_face(") && !has(joining, "store_cached_text_shape(") &&
                has(joining, "window.contextual(") && has(joining, "builder.add_glyph(") &&
                !has(joining, "cgpui/ui/") && !has(joining, "markdown/") && !has(joining, "IDWrite") &&
                has(read("packages/renderer/mcpp.toml"), "text_rich_joining.cpp") &&
                has(read("tests/renderer/mcpp.toml"), "text_rich_joining_test.cpp") &&
                has(read("tests/renderer/text_rich_joining_test.cpp"), "text_shape_cache_statistics("),
            "native joining context belongs to an independently tested renderer module");
    const auto ranges = read("src/core/text_mark_ranges_internal.hpp");
    require(has(marks, "constexpr bool text_combining_mark(") && !has(marks, "cgpui/") &&
                has(marks, "cursive_combining_mark(") && has(ranges, "cursive_mark_ranges") &&
                !has(ranges, "renderer/") && !has(ranges, "cgpui/") &&
                has(read("src/ui/text_grapheme.cpp"), "text_combining_mark(") &&
                has(read("src/renderer/text/text_measurement_grapheme.cpp"), "text_combining_mark(") &&
                has(read("src/renderer/text/text_measurement_bidi.cpp"), "detail::bidi_levels(") &&
                has(read("src/renderer/text/text_bidi_levels.cpp"), "text_shaping_decode_utf8("),
            "editor and renderer must share mark classification and decode direction from the base scalar");
    const auto cursive = read("src/renderer/text/text_cursive_internal.hpp");
    const auto prepend = read("src/core/text_prepend_internal.hpp");
    require(has(prepend, "constexpr bool text_prepend(") && !has(prepend, "#include") &&
                has(read("src/ui/text_grapheme.cpp"), "text_prepend(") &&
                has(read("src/renderer/text/text_measurement_grapheme.cpp"), "text_prepend(") &&
                has(joining, "text_prepend(") && has(read("tests/ui/mcpp.toml"), "text_prepend_test.cpp"),
            "editing, measurement and rich context must share a headless Prepend classifier");
    const auto stops = read("tests/ui/text_cursive_columns_test.cpp");
    require(has(cursive, "constexpr TextShapingScript cursive_script(") && !has(cursive, "cgpui/ui/") &&
                !has(cursive, "markdown/") && !has(cursive, "IDWrite") && has(joining, "cursive_script(") &&
                has(read("src/renderer/text/text_shaping_unicode.cpp"), "detail::cursive_script(") &&
                has(read("src/renderer/text/text_shaping_fallback.cpp"), "detail::cursive_script(") &&
                has(read("tests/ui/mcpp.toml"), "text_cursive_columns_test.cpp") &&
                has(stops, "next_grapheme_boundary(") && has(stops, "ScriptBreaks") &&
                has(stops, "text_shape_cache_statistics(") && !has(stops, "text_cursive_internal.hpp"),
            "native, fallback and style seams must share the same private script classification");
    const auto coverage = read("tests/renderer/text_cursive_raster_test.cpp");
    require(has(read("tests/renderer/mcpp.toml"), "text_cursive_raster_test.cpp") &&
                has(coverage, "measure_rich_text(") && has(coverage, "build_textured_glyph_quads(") &&
                has(coverage, "upload_records()") && has(coverage, "equal_coverage(") &&
                has(coverage, "--require-all") && !has(coverage, "rasterize_fallback_glyph(") &&
                !has(coverage, "IDWrite") && !has(coverage, "_internal.hpp"),
            "cursive coverage must use the shared public glyph planner and compare native atlas bytes");
    const auto attrs = read("include/cgpui/renderer/text/text_rich_text.hpp");
    require(has(attrs, "font_weight;") && has(attrs, "font_style;") && has(attrs, "measure_rich_text(") &&
                has(rich, "segment_text_graphemes(") && has(rich, "assign_text_grapheme_columns(") &&
                has(rich, "measure_shaped_text(") && !has(rich, "build_text_grapheme_columns(") &&
                has(rich, "NativeShapeBuilder") && !has(rich, "cgpui/ui/") && !has(rich, "markdown/") &&
                has(read("src/ui/paint_rich_text.cpp"), "measure_rich_text(") &&
                !has(paint_layout, "measure_rich_text(") && !has(read("src/ui/paint_text.cpp"), "measure_rich_text("),
            "font runs belong to the native renderer, not the plain paint path");
    require(has(read("packages/renderer/mcpp.toml"), "text_rich_measurement.cpp") &&
                has(read("tests/renderer/mcpp.toml"), "text_rich_measurement_test.cpp") &&
                has(read("tests/ui/mcpp.toml"), "paint_rich_font_test.cpp") &&
                has(read("tests/header_cleanliness/mcpp.toml"), "text_rich_text_header_cleanliness.cpp") &&
                has(read("scripts/ci/architecture-header-targets.txt"), "text_rich_text_header_cleanliness.cpp"),
            "rich fonts need renderer and paint regressions and an independent public header");
    require(has(decorations, "glyph.key.byte_offset") && has(decorations, "list.fill_rect(") &&
                !has(decorations, "measure_text(") && !has(decorations, "wrap_text_measurement(") &&
                has(read("src/ui/paint_rich_text.cpp"), "detail::paint_text_decorations(") &&
                !has(read("src/ui/paint_text.cpp"), "paint_text_decorations") &&
                has(read("tests/ui/mcpp.toml"), "paint_text_decorations_test.cpp"),
            "rich decorations must reuse shaped geometry and stay off the plain text path");
    require(has(read("src/renderer/text/text_glyph_raster.cpp"), "write_text_glyph_paint(") &&
                has(read("src/renderer/text/text_wrapping.cpp"), "write_text_glyph_paint(") &&
                has(read("src/renderer/text/text_visual_glyphs.cpp"), "write_text_glyph_paint(") &&
                has(read("tests/renderer/mcpp.toml"), "text_glyph_metadata_test.cpp"),
            "wrapped and plain glyphs must share paint metadata construction");
    const auto columns = read("src/renderer/text/text_measurement_grapheme.cpp");
    require(!has(columns, "vector<ShapedCluster>") && has(columns, "std::span<TextGraphemeColumn> columns") &&
                has(read("tests/renderer/mcpp.toml"), "text_grapheme_columns_test.cpp") &&
                has(read("tests/renderer/text_grapheme_columns_test.cpp"), "build_text_grapheme_columns("),
            "grapheme measurement must not materialize a second array of shaped clusters");
    require(has(dispatch, "find_cached_text_shape(") && has(dispatch, "store_cached_text_shape(") &&
                has(dispatch, "unsupported_font_source"),
            "dispatch must consult the shape cache and type test-font fallback");
    const std::string quads = read("src/renderer/planning/glyph_geometry.cpp");
    require(has(quads, "native_glyph_placement(") && has(quads, "cell_glyph_placement("),
            "Vulkan quads must place native glyphs by glyph id");
    const std::string module = read("packages/renderer/mcpp.toml") +
      read("packages/ui/mcpp.toml") +
      read("packages/renderer/build.mcpp");
    require(has(module, "[targets.cgpui_renderer]") && has(module, "[targets.cgpui_ui]") &&
                !has(module, "\"!../../src/ui/text_") && has(module, "\"../../src/renderer/text/text_shaping_directwrite.cpp\"") &&
                has(module, "\"../../src/renderer/text/text_dwrite_analysis_win32.cpp\"") &&
                has(module, "\"../../src/renderer/text/text_font_file_linux.cpp\"") &&
                has(module, "\"harfbuzz\""),
            "native shaping sources must have renderer ownership without mirrored UI exclusions");
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "Native text shaping structure failed: " << error.what() << '\n';
    return 1;
  }
}
