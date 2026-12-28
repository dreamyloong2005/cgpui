#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
namespace fs = std::filesystem;

std::string read(const std::string& path, int budget = 0) {
  std::ifstream file(fs::path(CGPUI_SOURCE_ROOT) / path);
  std::string value(std::istreambuf_iterator<char>{file}, {});
  if (value.empty() || (budget && std::ranges::count(value, '\n') + !value.ends_with('\n') > budget))
    throw std::runtime_error("missing or oversized: " + path);
  return value;
}

void independent(const std::string& file) {
  for (auto token : {"cgpui/ui/", "cgpui/renderer/", "cgpui/platform/", "markdown/workspace.hpp",
                     "workspace_internal.hpp", "preview_internal.hpp", "table_layout_internal.hpp",
                     "search_panel_internal.hpp"})
    if (file.contains(token))
      throw std::runtime_error(std::string("Markdown data depends on ") + token);
}
} // namespace

int main() try {
  const auto root = read("mcpp.toml");
  for (const auto* path : {"packages/markdown", "examples/markdown", "tests/markdown"})
    if (!root.contains(path)) return 1;
  for (const auto* name : {"core", "ui", "renderer", "app", "dock", "data_grid", "viewport", "dates"})
    if (read("packages/" + std::string(name) + "/mcpp.toml").contains("cgpui.markdown")) return 2;
  const auto package = read("packages/markdown/mcpp.toml");
  if (!package.contains("../../src/markdown/*.cpp") || !package.contains("cgpui.ui") ||
      package.contains("cgpui.data-grid") || package.contains("cgpui.dock") ||
      package.contains("cgpui.charts") || read("include/cgpui/prelude.hpp").contains("markdown/") ||
      read("examples/component_lab/mcpp.toml").contains("cgpui.markdown")) return 3;

  const auto checks = read("tests/header_cleanliness/mcpp.toml");
  const auto ci = read("scripts/ci/architecture-header-targets.txt");
  for (const std::string name : {"document", "inline", "editor", "workspace", "table"}) {
    const auto path = "cgpui/markdown/" + name + ".hpp";
    const auto leaf = read("include/" + path, 90);
    if (leaf.contains("internal.hpp") || leaf.contains("src/") ||
        leaf.contains(" { return ") || leaf.contains("windows.h")) return 4;
    if (name != "workspace") independent(leaf);
    const auto test = "markdown_" + name + "_header_cleanliness.cpp";
    if (!checks.contains(test) || !ci.contains(test) ||
        !read("tests/header_cleanliness/" + test, 5).contains(path)) return 5;
  }
  const auto directory = fs::path(CGPUI_SOURCE_ROOT) / "src/markdown";
  for (const std::string unit : {"document", "document_blocks", "document_lines", "editor",
                                 "editor_commands", "editor_cursor", "editor_blocks", "editor_list", "block_prefix",
                                 "editor_table", "editor_table_columns", "table", "inline", "preview",
                                 "editor_table_alignment", "editor_search", "table_layout", "workspace_tables",
                                 "workspace_table_paint", "workspace_table_range", "workspace_clipboard",
                                 "editor_table_range", "editor_table_tsv", "editor_table_transfer",
                                 "search_panel", "search_panel_input",
                                 "code_lexer", "code_fence", "code_styles"})
    if (!fs::is_regular_file(directory / (unit + ".cpp"))) throw std::runtime_error("missing " + unit);
  for (const auto& entry : fs::directory_iterator(directory)) {
    if (entry.path().extension() != ".cpp") continue;
    const auto name = entry.path().filename().string();
    const auto source = read("src/markdown/" + name, 165);
    if (source.contains("examples/") || source.contains("cgpui/prelude") ||
        source.contains("windows.h") || source.contains("data_grid/")) return 6;
    if (name.starts_with("document") || name == "inline.cpp" ||
        name == "code_lexer.cpp" || name == "code_fence.cpp" ||
        name == "table.cpp" || name == "editor_search.cpp" || name.starts_with("editor_table")) independent(source);
    if (name != "workspace_clipboard.cpp" && source.contains("_clipboard_text(")) return 6;
  }
  for (const std::string file : {"document_internal.hpp", "block_prefix_internal.hpp", "block_prefix.cpp",
                                 "table_internal.hpp", "editor_table_transfer_internal.hpp"})
    independent(read("src/markdown/" + file, 90));
  for (const std::string file : {"line_window", "code", "code_fence"})
    independent(read("src/markdown/" + file + "_internal.hpp", 60));
  const auto list = read("src/markdown/editor_list.cpp", 165);
  independent(list);
  independent(read("src/markdown/inline_delimiters_internal.hpp", 30));
  independent(read("src/markdown/editor_emphasis_internal.hpp", 40));
  independent(read("src/markdown/editor_inline_scope_internal.hpp", 35));
  const auto visible_api = read("include/cgpui/markdown/editor.hpp");
  const auto visible_detail = read("src/markdown/editor_visible_internal.hpp", 45);
  independent(visible_detail);
  const auto visible = read("src/markdown/editor_visible.cpp", 165);
  const auto body = read("src/markdown/editor_visible_scope.cpp", 120);
  const auto mapping = read("src/markdown/editor_visible_text.cpp", 70);
  const auto rewrite = read("src/markdown/editor_visible_erase.cpp", 95);
  const auto fragment = read("src/markdown/editor_visible_fragment.cpp", 105);
  const auto breaks = read("src/markdown/editor_visible_break.cpp", 155);
  const auto halves = read("src/markdown/editor_visible_lines.cpp", 145);
  const auto merge = read("src/markdown/editor_visible_merge.cpp", 115);
  independent(read("src/markdown/editor_visible_lines_internal.hpp", 35));
  independent(breaks);
  independent(visible);
  for (const auto* name : {"move_visible(", "erase_visible(", "replace_visible("})
    if (!visible_api.contains(std::string("bool ") + name) ||
        !visible.contains(std::string("Editor::") + name)) return 7;
  for (const auto* unit : {&body, &mapping, &rewrite, &fragment, &halves, &merge}) {
    independent(*unit);
    if (unit->contains("editor_internal.hpp") || unit->contains("state_->commit(")) return 7;
  }
  const auto keys = read("src/markdown/workspace_key.cpp");
  const auto input = read("src/markdown/workspace_input.cpp");
  const auto clipboard = read("src/markdown/workspace_clipboard.cpp");
  const auto paste_range = read("src/markdown/workspace_table_range.cpp");
  for (const auto* unit : {&keys, &input, &clipboard, &paste_range})
    if (unit->contains("VisibleText") || unit->contains("parse_inline(") || unit->contains("inline_mates(")) return 7;
  if (!visible_detail.contains("struct VisibleText") || visible_api.contains("VisibleText") ||
      !visible_detail.contains("visible_scope(") || !visible.contains("visible_scope(") ||
      !body.contains("visible_scope(") || !body.contains("line_budget") || !body.contains("inline_scope(") ||
      !visible.contains("scope->accepts(") || !visible.contains("view.rewrite(") ||
      !mapping.contains("VisibleText::adjacent(") || !mapping.contains("inline_spans(") ||
      !mapping.contains("next_cursor(") || !rewrite.contains("VisibleText::rewrite(") ||
      !rewrite.contains("preserves(") || !fragment.contains("VisibleText::preserves(") ||
      !fragment.contains("parse_inline(") || !fragment.contains("VisibleText::portion(") ||
      !fragment.contains("rewrite(") || !visible_api.contains("bool break_visible(") ||
      !breaks.contains("Editor::break_visible(") || !breaks.contains("view.portion(") ||
      !breaks.contains("detail::next_marker(") || !list.contains("detail::next_marker(") ||
      !breaks.contains("detail::line_ending(") || !breaks.contains("detail::join_lines(") ||
      !breaks.contains("detail::break_selection(") || !breaks.contains("State::batch_bytes") ||
      !halves.contains("table_seam(") || !halves.contains("nested_marker(") ||
      !halves.contains("valid_table_field(") || !halves.contains("view.portion(") ||
      !halves.contains("visible_scope(") || !halves.contains("line_ending(") ||
      !visible.contains("detail::merge_selection(") || !visible.contains("State::batch_bytes") ||
      !halves.contains("retain_selection(") || !merge.contains("retain_selection(") ||
      !merge.contains("merged_shape(") || !merge.contains("same_runs(") || !merge.contains("joined.stops") ||
      merge.contains("visible_scope(") || merge.contains("join_lines(") || merge.contains(".reset(") ||
      halves.contains("parse_inline(") || halves.contains("next_marker(") ||
      !breaks.contains("state_->commit(") || breaks.contains("replace(") || breaks.contains("reset(") ||
      breaks.contains("parse_inline(") || visible.contains("parse_inline(") ||
      !keys.contains("editor.move_visible(") || !keys.contains("editor.erase_visible(") ||
      !keys.contains("editor.break_visible(") || !body.contains("visible_break(") ||
      !rewrite.contains("VisibleText::split(") || !mapping.contains("toggle_placeholder(") ||
      !input.contains("editor.replace_visible(ime->text)") || !input.contains("editor.replace_visible(text->text)") ||
      !paste_range.contains("editor.replace_visible(") || !clipboard.contains("editor.erase_visible(") ||
      !clipboard.contains("detail::copy_visible_selection(")) return 7;
  const auto delimiters = read("src/markdown/inline_delimiters.cpp", 165);
  const auto emphasis = read("src/markdown/editor_emphasis.cpp", 150);
  const auto verification = read("src/markdown/editor_inline_verify.cpp", 80);
  const auto placeholder = read("src/markdown/editor_placeholder.cpp", 55);
  const auto markers = read("src/markdown/editor_commands.cpp", 65);
  const auto scope = read("src/markdown/editor_inline_scope.cpp", 105);
  const auto lines = read("src/markdown/editor_inline_lines.cpp", 115);
  for (const auto* unit : {&delimiters, &emphasis, &verification, &markers, &placeholder, &scope, &lines})
    independent(*unit);
  for (const auto* unit : {&markers, &lines})
    if (!unit->contains("detail::inline_scope(") || !unit->contains("scope->accepts(") ||
        unit->contains("block_prefix(") || unit->contains("inline_mates(") || unit->contains("parse_inline("))
      return 7;
  if (!markers.contains("state_->change_inline_lines(") || !lines.contains("Editor::State::change_inline_lines(") ||
      !lines.contains("batch_bytes") || !lines.contains("detail::change_emphasis(") ||
      !lines.contains("return commit(") || lines.contains("document.replace(") ||
      !scope.contains("heading_parts(") || !scope.contains("block_prefix(") ||
      !scope.contains("promotes_previous_row(") || !scope.contains("valid_table_field(")) return 7;
  if (!delimiters.contains("pair_bytes(") || !delimiters.contains("stack.resize(base)") ||
      !read("src/markdown/inline.cpp", 90).contains("detail::inline_mates(") ||
      !emphasis.contains("inline_mates(") || !emphasis.contains("same_inline_content(") ||
      !emphasis.contains("classify_emphasis(") || !verification.contains("classify_emphasis(") ||
      !emphasis.contains("inline_spans(s, mates)") || !markers.contains("detail::toggle_placeholder(") ||
      !placeholder.contains("same_inline_content(") || placeholder.contains("state_->commit(") ||
      !verification.contains("parse_inline(change.text)") || !markers.contains("detail::change_emphasis(") ||
      delimiters.contains("editor_internal.hpp") ||
      emphasis.contains("state_->commit(") || verification.contains("state_->commit(")) return 7;
  const auto batch = read("src/markdown/editor_block_range.cpp", 165);
  independent(batch);
  const auto heading = read("src/markdown/editor_heading.cpp", 140);
  independent(heading);
  independent(read("src/markdown/heading_internal.hpp", 35));
  independent(read("src/markdown/heading.cpp", 60));
  const auto edge = read("src/markdown/workspace_heading.cpp", 60);
  if (!heading.contains("Editor::set_heading(") || !heading.contains("Editor::cycle_heading(") ||
      !heading.contains("Editor::finish_heading(") || !edge.contains("editor.finish_heading()") ||
      !edge.contains("cached->id == block->id") || edge.contains("parse_inline(") ||
      !heading.contains("batch_bytes") || !heading.contains("detail::heading_parts(") ||
      !read("src/markdown/preview.cpp").contains("heading_parts(raw)") ||
      !read("src/markdown/workspace_key.cpp").contains("editor.cycle_heading()") ||
      !read("src/markdown/workspace_projection.cpp").contains("row.preview.heading_level")) return 7;
  for (const auto* unit : {"editor_fence", "editor_list", "editor_heading"})
    if (!read("src/markdown/" + std::string(unit) + ".cpp").contains("detail::line_ending(")) return 7;
  const auto ending = read("src/markdown/editor_line_ending.cpp", 25);
  independent(ending);
  if (!ending.contains("line_ending(") || read("src/markdown/document_lines.cpp").contains("line_ending("))
    return 7;
  const auto fence = read("src/markdown/editor_fence.cpp", 130);
  independent(fence);
  if (!fence.contains("Editor::toggle_code_fence(") || !fence.contains("batch_bytes") ||
      !fence.contains("detail::opens_fence(") || !fence.contains("detail::in_open_fence(") ||
      !read("src/markdown/workspace_key.cpp").contains("editor.toggle_code_fence()")) return 7;
  if (!batch.contains("Editor::State::change_lines(") || !batch.contains("Editor::indent_list(") ||
      !batch.contains("Editor::quote_lines(") || !batch.contains("Editor::toggle_task(") ||
      !read("src/markdown/document_blocks.cpp").contains("list_marker(")) return 7;
  if (list.contains("table_range(") || list.contains("table_internal.hpp")) return 7;
  for (const std::string file : {"editor_list", "editor_block_range", "preview"})
    if (!read("src/markdown/" + file + ".cpp").contains("block_prefix(")) return 7;
  if (!list.contains("Editor::continue_block(") ||
      !read("src/markdown/workspace_key.cpp").contains("editor.remove_block_prefix()")) return 7;
  const auto projection = read("src/markdown/workspace_projection.cpp", 100);
  const auto targets = read("src/markdown/workspace_destination.cpp", 60);
  const auto drag = read("src/markdown/preview_selection.cpp", 75);
  const auto hit = read("src/markdown/preview_hit.cpp", 65);
  if (!drag.contains("bool label_drag(") || !hit.contains("row.destinations") ||
      !read("src/markdown/preview_hit_internal.hpp", 40).contains("struct LabelHit") ||
      hit.contains("parse_inline(") || hit.contains("workspace_internal.hpp") ||
      drag.contains("parse_inline(") || drag.contains("workspace_internal.hpp") ||
      !read("src/markdown/workspace_input.cpp").contains("detail::label_drag(") ||
      !targets.contains("Workspace::preview_has_label()") ||
      !read("src/markdown/inline.cpp").contains("span.label_begin") ||
      !read("src/markdown/preview.cpp").contains("span.label_begin")) return 7;
  if (!targets.contains("row.preview.destinations") || targets.contains("parse_inline(") ||
      !read("src/markdown/preview.cpp").contains("out.destinations.push_back(") ||
      !read("src/markdown/workspace_key.cpp").contains("destination()") ||
      !read("examples/markdown/scene.cpp").contains("preview_has_destination()")) return 7;
  if (!projection.contains("wrap_text_measurement(") || !projection.contains("literal_line") ||
      !read("src/markdown/workspace_paint.cpp").contains("literal_line") ||
      !read("src/markdown/workspace.cpp").contains("default_text_shaping_backend()")) return 7;
  const auto cursor = read("src/markdown/editor_cursor.cpp");
  if (!projection.contains("detail::line_window(") || !projection.contains("Workspace::source_window(") ||
      !cursor.contains("detail::index_near(") ||
      !read("src/markdown/line_window.cpp", 60).contains("index_near(") ||
      !read("src/markdown/workspace_tables.cpp").contains("detail::line_budget")) return 7;
  const auto walk = read("src/ui/text_grapheme.cpp", 130);
  const auto leaf = read("include/cgpui/ui/detail/text_grapheme.hpp", 45);
  if (walk.contains("markdown") || leaf.contains("markdown") || leaf.contains(" { return ") ||
      read("include/cgpui/ui/text.hpp").contains("text_grapheme.hpp") ||
      !read("src/ui/text_model_navigation.cpp").contains("detail::next_grapheme_boundary(") ||
      !read("tests/ui/mcpp.toml").contains("text_grapheme_test.cpp") ||
      !read("tests/ui/text_grapheme_test.cpp", 90).contains("can_restart_grapheme(") ||
      cursor.contains("ui/text_model.hpp") || cursor.contains("move_cursor_next(")) return 7;
  for (const auto* step : {"can_restart_grapheme(", "next_grapheme_boundary("})
    if (!leaf.contains(step) || !walk.contains(step) || !cursor.contains(step)) return 7;
  if (!checks.contains("text_grapheme_header_cleanliness.cpp") ||
      !ci.contains("text_grapheme_header_cleanliness.cpp") ||
      !read("tests/header_cleanliness/text_grapheme_header_cleanliness.cpp", 5).contains("detail/text_grapheme.hpp") ||
      !cursor.contains("checkpoints.for_line(revision, base)") || cursor.contains("std::string(") ||
      !projection.contains("projection_checkpoints.for_line(editor.revision(), at)")) return 7;
  const auto document = read("src/markdown/document.cpp");
  const auto editor = read("src/markdown/editor.cpp");
  auto index = read("src/markdown/line_index.cpp", 150);
  // Only the borrowed scalar walk, never TextModel or a UI runtime.
  const std::string grapheme = "#include \"cgpui/ui/detail/text_grapheme.hpp\"";
  if (!index.contains(grapheme)) return 7;
  index.erase(index.find(grapheme), grapheme.size());
  independent(index);
  const auto cache = read("src/markdown/line_window_internal.hpp");
  if (!index.contains("LineCheckpoints::can_rebase(") || !editor.contains("checkpoints.rebase(") ||
      !index.contains("LineCheckpoints::keep_prefix(") || !editor.contains("checkpoints.keep_prefix(") ||
      !index.contains("void index_near(") || cursor.contains("void index_near(") ||
      editor.contains("LineCheckpoints::") || index.contains("editor_internal.hpp") ||
      !cache.contains("keep_prefix(") || !cache.contains("can_rebase(")) return 7;
  if (!document.contains("Document::splice(") ||
      !editor.contains("Editor::State::apply(") ||
      !read("src/markdown/editor_table_columns.cpp").contains("Splice::checked_table") ||
      !read("src/markdown/editor_table_tsv.cpp").contains("valid_table_field(") ||
      !read("src/markdown/editor_table.cpp").contains("next_cursor(") ||
      !cursor.contains("std::size_t next_cursor(")) return 7;
  for (const auto* unit : {"editor_search", "editor_table_columns", "editor_block_range"})
    if (!read("src/markdown/" + std::string(unit) + ".cpp").contains("batch_bytes")) return 7;
  for (const std::string file : {"document_blocks", "editor_table_columns", "editor_table_patch"})
    if (!read("src/markdown/" + file + ".cpp").contains("promotes_previous_row(")) return 7;
  const auto patch = read("src/markdown/editor_table_patch.cpp", 60);
  const auto format = read("src/markdown/editor_table_format.cpp", 80);
  const auto paste = read("src/markdown/editor_table_transfer.cpp", 100);
  for (const auto* unit : {&format, &paste})
    if (!unit->contains("detail::TablePatch") || !unit->contains("patch.finish_row(") ||
        unit->contains("document.replace(")) return 7;
  if (!markers.contains("state_->change_table_format(") || !format.contains("detail::change_emphasis(") ||
      !format.contains("detail::inline_line_limit") || !format.contains("detail::valid_table_field(") ||
      !format.contains("Splice::checked_table") ||
      format.contains("parse_inline(") || format.contains("paste_table_range(") ||
      !patch.contains("table_transfer_bytes") || !patch.contains("paragraph_line(") ||
      !patch.contains("fields_in(") || patch.contains("change_emphasis(")) return 7;
  const auto blocks = read("src/markdown/document_blocks.cpp");
  if (!document.contains("detail::table_row_end(") || !document.contains("keeps_table(") ||
      !blocks.contains("= table_row_end(") || !blocks.contains("doc.line(row") ||
      blocks.contains("find_first_of(\"\\r\\n\"")) return 7;
  if (!read("include/cgpui/markdown/table.hpp").contains("struct TableRange") ||
      !read("src/markdown/editor_table_range.cpp").contains("Editor::select_table_range(") ||
      !read("src/markdown/editor_table_tsv.cpp").contains("utf8::valid(") ||
      !read("src/markdown/editor_table_transfer.cpp").contains("state_->commit(") ||
      !read("src/markdown/workspace_table_range.cpp").contains("editor.paste_table_range(") ||
      !read("src/markdown/workspace_input.cpp").contains("editor.select_table_range(") ||
      !read("src/markdown/workspace_table_paint.cpp").contains("range->contains(")) return 7;
  if (!read("include/cgpui/ui/search_field.hpp", 90).contains("TextModel") ||
      !read("src/markdown/document.cpp").contains("utf8::valid") ||
      !read("src/markdown/search_panel_internal.hpp", 90).contains("SearchField") ||
      !read("src/markdown/search_panel.cpp").contains("replace_all(")) return 7;
  const auto geometry = read("src/markdown/workspace_geometry.cpp", 65);
  if (!geometry.contains("line.grapheme_columns") || !geometry.contains("Workspace::State::paint_selection(") ||
      !geometry.contains("text_visual_caret_x(") || !geometry.contains("text_visual_ranges(") ||
      !geometry.contains("detail::next_cursor(") || !geometry.contains("hit_test_text_position(") ||
      !read("src/markdown/workspace_input.cpp").contains("line_hit(") ||
      !read("src/markdown/workspace_tables.cpp").contains("line_hit(") ||
      !read("src/markdown/preview.cpp").contains("style.font_weight") ||
      !read("src/markdown/preview.cpp").contains("style.font_style")) return 7;
  for (const auto* unit : {"workspace_input", "workspace_projection", "workspace_paint"})
    if (!read("src/markdown/" + std::string(unit) + ".cpp").contains("row.measure(")) return 7;
  for (const auto* unit : {"workspace_row", "workspace_geometry",
                           "workspace_tables", "workspace_table_paint", "table_layout"})
    if (!read("src/markdown/" + std::string(unit) + ".cpp").contains("measure_rich_text(")) return 7;
  if (!read("src/markdown/table_layout_internal.hpp", 90).contains("TableColumn") ||
      !read("src/markdown/workspace_tables.cpp").contains("Workspace::State::reuse_table_page(") ||
      !read("src/markdown/workspace_tables.cpp").contains("hit_table(") ||
      !read("src/markdown/workspace_tables.cpp").contains("Workspace::set_table_sizing(") ||
      !read("examples/markdown/file.cpp").contains("TableSizing::adaptive") ||
      !read("src/markdown/workspace_table_paint.cpp").contains("paint_table(")) return 7;
  if (!read("src/markdown/code_fence.cpp").contains("lex_code(") ||
      !read("src/markdown/code_styles.cpp").contains("code_preview(") ||
      !read("src/markdown/workspace_internal.hpp", 90).contains("CodeFence")) return 7;
  for (const std::string file : {"document", "document_blocks", "editor", "inline", "table"})
    if (read("src/markdown/" + file + ".cpp").contains("code_internal.hpp") ||
        read("src/markdown/" + file + ".cpp").contains("code_fence_internal.hpp")) return 7;
  for (const std::string file : {"document_blocks", "editor_blocks", "editor_table",
                                 "editor_table_columns", "editor_table_alignment", "table_layout", "preview"})
    if (!read("src/markdown/" + file + ".cpp").contains("table_internal.hpp")) return 7;
  if (!read("src/markdown/editor_internal.hpp", 90).contains("Document") ||
      !read("src/markdown/preview_internal.hpp", 90).contains("RichTextRun")) return 7;

  const auto example = read("examples/markdown/mcpp.toml");
  if (!example.contains("targets.lab_markdown]") || !example.contains("cgpui.markdown")) return 8;
  for (const std::string file : {"scene.cpp", "main.cpp", "file.cpp"})
    if (!example.contains('"' + file + '"') ||
        read("examples/markdown/" + file, 165).contains("src/markdown/")) return 8;
  const auto suite = read("tests/markdown/mcpp.toml");
  const auto bidi = read("tests/markdown/rich_bidi_workspace_test.cpp", 160);
  if (!suite.contains("rich_bidi_workspace_test.cpp") || !bidi.contains("dispatch_pointer_move(") ||
      !bidi.contains("ime_text_input_placement") || !bidi.contains("glyph_index") ||
      bidi.contains("hit_test_text_position(") || bidi.contains("measure_rich_text(") ||
      bidi.contains("text_visual_") || bidi.contains("src/renderer/")) return 9;
  const auto controls = read("tests/markdown/rich_controls_workspace_test.cpp", 135);
  if (!suite.contains("rich_controls_workspace_test.cpp") || !controls.contains("dispatch_pointer_move(") ||
      !controls.contains("read_from_clipboard()") || !controls.contains("ime_text_input_placement") ||
      controls.contains("text_visual_") || controls.contains("src/renderer/")) return 9;
  const auto joining = read("tests/markdown/rich_joining_workspace_test.cpp", 160);
  if (!joining.contains("shape_text(") || !joining.contains("ime_text_input_placement") ||
      joining.contains("measure_rich_text(") || joining.contains("src/renderer/")) return 9;
  const auto scripts = read("tests/markdown/rich_script_workspace_test.cpp", 160);
  if (!scripts.contains("shape_text(") || !scripts.contains("text_glyph_paint_metadata(") ||
      !scripts.contains("ime_text_input_placement") || !scripts.contains("dispatch_keystroke(") ||
      !scripts.contains("can_redo(") || scripts.contains("measure_rich_text(") || scripts.contains("src/")) return 9;
  const auto joining_cost = read("tests/markdown/rich_joining_cost_test.cpp", 135);
  if (!joining_cost.contains("text_shape_cache_statistics(") || !joining_cost.contains("workspace.paint(") ||
      !joining_cost.contains("replace_visible(") || !joining_cost.contains("--latin-first") ||
      joining_cost.contains("src/")) return 9;
  const auto discover = suite.find("discover");
  if (!suite.contains("targets.lab_markdown_probe]") || discover == std::string::npos) return 9;
  const auto replay = read("tests/markdown/roundtrip_steps.hpp", 140);
  if (!suite.contains("targets.lab_markdown_roundtrip]") ||
      suite.find("main = \"roundtrip_native.cpp\"") >= discover ||
      !read("tests/markdown/roundtrip_test.cpp", 35).contains("RoundTripSteps") ||
      !read("tests/markdown/roundtrip_native.cpp", 90).contains("RoundTripSteps") ||
      !read("tests/markdown/roundtrip_files.hpp", 90).contains("std::ios::noreplace") ||
      !replay.contains("same_parse(") || replay.contains("std::ofstream")) return 9;
  const auto evidence = read("scripts/dev/markdown_probe_evidence.py", 155);
  const auto driver = read("scripts/dev/check_markdown_probe.py", 100);
  if (!evidence.contains("def check(") || !evidence.contains("visible_lines") || !evidence.contains("visible_merge") ||
      evidence.contains("subprocess") ||
      !driver.contains("from markdown_probe_evidence import check") || !driver.contains("CGPUI_RENDERER") ||
      !read("tests/ci/markdown_probe_fixture_test.py", 150).contains("allow_software") ||
      !read("tests/ci/markdown_probe_command_test.py", 110).contains("test_swapped_executable")) return 9;
  const auto wide = read("scripts/dev/markdown_wide_samples.py", 110);
  const auto timing = read("scripts/dev/markdown_joining_samples.py", 100);
  const auto rotation = read("scripts/dev/markdown_pairs.py", 80);
  if (timing.contains("subprocess") || !timing.contains("evictions") || !timing.contains("def compare(") ||
      !rotation.contains("warmup_excluded") || !rotation.contains("identity(path)") ||
      !read("scripts/dev/compare_markdown_joining.py", 55).contains("markdown_joining_samples") ||
      !read("tests/ci/markdown_joining_fixture_test.py", 135).contains("compare(")) return 9;
  if (!wide.contains("edit_total_us") || wide.contains("subprocess") ||
      !read("scripts/dev/compare_markdown_wide.py", 95).contains("markdown_wide_samples") ||
      !read("tests/ci/markdown_wide_fixture_test.py", 150).contains("edit_total_us")) return 9;
  independent(read("tests/markdown/model_cost.hpp", 45));
  independent(read("tests/markdown/table_column_cost.hpp", 100));
  const auto actions = read("tests/markdown/cursor_action_cost.hpp", 75);
  independent(actions);
  const auto samples = read("scripts/dev/markdown_cost_samples.py", 130);
  const auto pairs = read("scripts/dev/compare_markdown_cost.py", 90);
  if (!samples.contains("def parse(") || samples.contains("subprocess") ||
      !pairs.contains("markdown_cost_samples") || !pairs.contains("interleave(") ||
      !pairs.contains("--transactions") || !samples.contains("undo_jump") ||
      !pairs.contains("--actions") || !samples.contains("select_roundtrip") ||
      !actions.contains("select_backspace") || !actions.contains(".backspace()") ||
      !read("tests/markdown/table_cost.cpp").contains("--rows") ||
      !read("tests/markdown/table_cost.cpp").contains("--columns") ||
      !read("tests/ci/markdown_cost_fixture_test.py", 155).contains("compare(")) return 9;
  for (const std::string name : {"table_cost", "cursor_cost"}) {
    if (!suite.contains("targets.lab_markdown_" + name + "]") ||
        !suite.contains("main = \"" + name + ".cpp\"") || suite.rfind(name + ".cpp") >= discover) return 9;
    const auto cost = read("tests/markdown/" + name + ".cpp", name == "table_cost" ? 100 : 120);
    independent(cost);
    if (!cost.contains("model_cost.hpp")) return 9;
    if (name == "cursor_cost" && (!cost.contains("--transactions") || !cost.contains("insert_jump") ||
                                  !cost.contains("undo_jump") || !cost.contains("--actions") ||
                                  !cost.contains("cursor_action_cost.hpp"))) return 9;
  }
  const auto probe = read("tests/markdown/native.cpp", 175);
  const auto sequence = read("tests/markdown/probe_sequence.hpp", 90);
  const auto visible_probe = read("tests/markdown/visible_edit_probe.hpp", 165);
  const auto split_probe = read("tests/markdown/visible_break_probe.hpp", 165);
  const auto merge_probe = read("tests/markdown/visible_merge_probe.hpp", 165);
  if (!probe.contains("sequence.merge.frames()") || !probe.contains("sequence.merge.merged()") ||
      !sequence.contains("advance(merge,") || !sequence.contains("\"merge\", merge)") ||
      !merge_probe.contains("ime_text_input_placement") || !merge_probe.contains("text_selection_command_count") ||
      !merge_probe.contains("parse_inline(") || !merge_probe.contains("physical_input=0")) return 9;
  independent(read("tests/markdown/visible_lines_replay_test.cpp", 155));
  independent(read("tests/markdown/visible_lines_edges_test.cpp", 135));
  independent(read("tests/markdown/visible_lines_edit_edges_test.cpp", 135));
  independent(read("tests/markdown/visible_lines_edit_replay_test.cpp", 150));
  if (!probe.contains("sequence.lines.frames()") || !sequence.contains("advance(lines,") ||
      !sequence.contains("\"lines\", lines)") ||
      !read("tests/markdown/visible_lines_probe.hpp", 165).contains("ime_text_input_placement")) return 9;
  independent(read("tests/markdown/visible_break_edges_test.cpp", 130));
  independent(read("tests/markdown/visible_break_replay_test.cpp", 145));
  if (!probe.contains("sequence.split.frames()") || !probe.contains("sequence.split.extra_block()") ||
      !split_probe.contains("ime_text_input_placement") || !split_probe.contains("text_selection_command_count") ||
      !sequence.contains("advance(split,") || !sequence.contains("\"split\", split)")) return 9;
  independent(read("tests/markdown/visible_edit_replay_test.cpp"));
  if (!probe.contains("sequence.visible.frames()") || !visible_probe.contains("ime_text_input_placement") ||
      !visible_probe.contains("text_selection_command_count") || !sequence.contains("advance(visible,") ||
      !sequence.contains("\"visible\", visible)")) return 9;
  const auto pixels = read("tests/markdown/heading_pixels.hpp", 110);
  const auto inline_pixels = read("tests/markdown/inline_edit_pixels.hpp", 150);
  const auto faces = read("tests/markdown/inline_face_pixels.hpp", 165);
  const auto table_pixels = read("tests/markdown/table_format_pixels.hpp", 125);
  if (!table_pixels.contains("ticket_.frame()->key") || !table_pixels.contains("pixel_rgba8(") ||
      !table_pixels.contains("patch != reference") || !probe.contains("sequence.format.frames()") ||
      !read("tests/markdown/table_format_probe.hpp", 155).contains("pixels_.check(")) return 9;
  if (!inline_pixels.contains("InlineFacePixels::matches(") || !faces.contains("pixel_rgba8(") ||
      !faces.contains("shape_text(") || !faces.contains("build_textured_glyph_quads(") ||
      faces.contains("measure_rich_text(")) return 9;
  if (!inline_pixels.contains("ticket_.frame()->key") || !inline_pixels.contains("control_") ||
      !read("tests/markdown/inline_edit_probe.hpp").contains("pixels_.check(")) return 9;
  if (!pixels.contains("ticket_.frame()->key") || !pixels.contains("control_") ||
      !read("tests/markdown/heading_probe.hpp").contains("pixels_.check(")) return 9;
  if (!probe.contains("probe_sequence.hpp") || !probe.contains("sequence.step(") ||
      !probe.contains("view.take_work()") ||
      !read("tests/markdown/probe_view.hpp", 45).contains("work_.projected +=")) return 9;
  for (const std::string helper : {"latency.hpp", "list_probe.hpp", "block_range_probe.hpp", "wide_probe.hpp",
                                   "fence_edit_probe.hpp", "heading_probe.hpp", "inline_edit_probe.hpp", "inline_lines_probe.hpp",
                                   "destination_probe.hpp", "label_probe.hpp", "visible_edit_probe.hpp", "visible_break_probe.hpp",
                                   "visible_lines_probe.hpp", "visible_merge_probe.hpp",
                                   "table_probe.hpp", "table_geometry_probe.hpp", "table_reflow_probe.hpp",
                                   "table_range_probe.hpp", "table_format_probe.hpp", "code_probe.hpp", "search_probe.hpp"}) {
    const auto code = read("tests/markdown/" + helper, 165);
    const auto& host = helper == "latency.hpp" || helper == "table_reflow_probe.hpp" ? probe : sequence;
    if (!host.contains('"' + helper + '"') || !code.contains("present_count") ||
        !code.contains("source.value") || !code.contains("preview.value")) return 9;
  }
  for (const std::string file : {"document_test.cpp", "lines_test.cpp", "incremental_test.cpp", "indexed_blocks_test.cpp",
                                 "inline_test.cpp", "inline_nested_test.cpp", "inline_edit_test.cpp", "rich_font_workspace_test.cpp",
                                 "rich_joining_workspace_test.cpp", "rich_joining_cost_test.cpp", "rich_script_workspace_test.cpp",
                                 "inline_edit_workspace_test.cpp", "inline_edit_replay_test.cpp", "inline_caret_test.cpp",
                                 "inline_lines_workspace_test.cpp", "inline_lines_replay_test.cpp", "inline_lines_edges_test.cpp",
                                 "visible_edit_workspace_test.cpp", "visible_edit_replay_test.cpp", "visible_edit_edges_test.cpp",
                                 "visible_break_workspace_test.cpp", "visible_break_replay_test.cpp", "visible_break_edges_test.cpp",
                                 "visible_lines_workspace_test.cpp", "visible_lines_replay_test.cpp", "visible_lines_edges_test.cpp",
                                 "visible_lines_edit_workspace_test.cpp", "visible_lines_edit_replay_test.cpp",
                                 "visible_lines_edit_edges_test.cpp",
                                 "editor_test.cpp", "preview_test.cpp", "block_commands_test.cpp",
                                 "list_commands_test.cpp", "list_workspace_test.cpp", "workspace_test.cpp",
                                 "block_range_test.cpp", "block_range_workspace_test.cpp", "wide_line_test.cpp",
                                 "fence_edit_test.cpp", "fence_workspace_test.cpp", "roundtrip_test.cpp",
                                 "heading_edit_test.cpp", "heading_workspace_test.cpp", "heading_edges_test.cpp",
                                 "heading_replay_test.cpp",
                                 "wide_pointer_test.cpp", "wide_workspace_test.cpp", "wide_navigation_test.cpp",
                                 "wide_edges_test.cpp", "destination_workspace_test.cpp",
                                 "label_workspace_test.cpp", "label_pointer_test.cpp",
                                 "table_test.cpp", "table_incremental_test.cpp", "file_test.cpp", "native.cpp",
                                 "table_splice_test.cpp", "table_reflow_test.cpp",
                                 "table_column_limit_test.cpp", "table_column_guard_test.cpp", "table_column_replay_test.cpp",
                                 "batch_limit_test.cpp", "table_range_scale_test.cpp",
                                 "workspace_clipboard_test.cpp", "extreme_cursor_test.cpp",
                                 "cursor_rebase_test.cpp", "cursor_checkpoint_test.cpp", "cursor_prepend_test.cpp",
                                 "editor_search_test.cpp", "search_workspace_test.cpp", "search_edges_test.cpp",
                                 "table_alignment_test.cpp", "table_range_test.cpp", "table_range_workspace_test.cpp",
                                 "table_format_replay_test.cpp", "table_format_workspace_test.cpp", "table_format_edges_test.cpp",
                                 "table_layout_test.cpp", "table_pointer_test.cpp", "table_window_test.cpp",
                                 "code_lexer_test.cpp", "code_fence_test.cpp", "code_workspace_test.cpp"}) {
    if (suite.find('"' + file + '"', file == "native.cpp" ? 0 : discover) == std::string::npos) return 10;
    read("tests/markdown/" + file);
  }
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 11;
}
