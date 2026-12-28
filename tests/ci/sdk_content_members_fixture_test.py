"""Object-level boundaries, independent of CMake archive order or package inventories."""

from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/ci"))
from sdk_consumer_content import content_members


class ContentMembers(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory(prefix="SDK map ")
        self.addCleanup(tmp.cleanup)
        self.build = Path(tmp.name)

    def test_layout_and_paint_must_not_pull_window_input(self):
        path = self.build / "content.map"
        for win, pattern in ((True, " 0001:004 symbol f cgpui_{}:{}.obj\n"),
                             (False, "/tmp/Local SDK/lib/libcgpui_{}.a({}.o)\n")):
            member = pattern.format
            chart = "".join(member("charts", obj) for obj in ("chart", "scale", "pick")) + member("raster", "batch")
            labels = member("charts", "paint") + member("charts", "tick_label")
            model = ("document document_blocks document_lines editor editor_cursor editor_commands editor_blocks "
                     "editor_table editor_table_columns editor_table_alignment editor_search line_index table")
            editor = "".join(member("markdown", obj) for obj in model.split()) + member("ui", "text_grapheme") + member("core", "utf8")
            for target, body in (("sdk_charts_consumer", chart + labels), ("sdk_notebook_consumer", chart + editor)):
                path.write_text(body)
                self.assertIn("cgpui_charts:pick", content_members(path, win, target))
                for obj in ("market", "market_raster", "chart_market"):
                    path.write_text(body + member("charts", obj))
                    with self.subTest(target=target, windows=win, obj=obj), self.assertRaisesRegex(
                            ValueError, "cgpui_charts:" + obj):
                        content_members(path, win, target)
                for invalid in (body + member("charts", "input"), body + member("charts", "compact_upload"),
                                body + member("charts", "keyboard_pick"), body + member("charts", "keyboard_brush"),
                                body + member("ui", "runtime_context_input"), body + member("devtools", "session"),
                                chart, "LOAD lib/libcgpui_charts.a"):
                    path.write_text(invalid)
                    with self.subTest(target=target, windows=win), self.assertRaisesRegex(ValueError, target):
                        content_members(path, win, target)
            path.write_text(chart + labels + member("charts", "label"))
            self.assertIn("cgpui_charts:label", content_members(path, win, "sdk_charts_consumer"))
            # A single formatting or painting object is enough to break the
            # raster-only notebook boundary; test each without the others.
            for obj in ("label", "paint", "tick_label", "semantics"):
                path.write_text(chart + editor + member("charts", obj))
                with self.subTest(windows=win, obj=obj), self.assertRaisesRegex(ValueError, "cgpui_charts:" + obj):
                    content_members(path, win, "sdk_notebook_consumer")
            for target, body in (("sdk_markdown_consumer", editor), ("sdk_notebook_consumer", chart + editor)):
                path.write_text(body)
                self.assertIn("cgpui_markdown:table", content_members(path, win, target))
                ui = ("block_prefix editor_list editor_block_range editor_fence code_lexer code_fence code_styles "
                      "editor_line_ending heading editor_heading workspace_heading "
                      "inline_delimiters editor_emphasis editor_inline_verify editor_placeholder "
                      "editor_inline_scope editor_inline_lines editor_table_patch editor_table_format workspace_geometry "
                      "editor_visible editor_visible_scope editor_visible_text editor_visible_erase "
                      "editor_visible_break editor_visible_fragment editor_visible_lines editor_visible_merge "
                      "workspace_key workspace_input workspace_clipboard "
                      "workspace workspace_paint workspace_projection workspace_destination line_window table_layout workspace_tables "
                      "workspace_table_paint workspace_table_range editor_table_range editor_table_transfer "
                      "editor_table_tsv preview preview_hit preview_selection inline search_field search_field_input "
                      "search_panel search_panel_input")
                extras = [("ui", obj) for obj in ("search_field", "search_field_input", "text_model",
                                                 "text_model_navigation", "text_model_lines",
                                                 "paint_text_layout", "paint_text_decorations")]
                extras.append(("renderer", "text_rich_measurement"))
                for lib, obj in extras + [("core", "other")] + [("markdown", unit) for unit in ui.split()]:
                    path.write_text(body + member(lib, obj))
                    with self.subTest(target=target, windows=win, obj=obj), self.assertRaisesRegex(ValueError, obj):
                        content_members(path, win, target)


if __name__ == "__main__":
    unittest.main()
