"""Regression tests for the strict native WPT inventory, transport and gate."""
from pathlib import Path
import json
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_wpt
from grid_wpt_support import cascade, corpus, evaluate, geometry, inventory, protocol, report
from grid_wpt_support.fixtures import Fixture


class RunnerTest(unittest.TestCase):
    def test_report_replacement_is_atomic(self):
        with tempfile.TemporaryDirectory() as folder, patch("builtins.print"):
            path = Path(folder) / "all-report.json"
            report.write(path, {}, [], {"clean": False})
            original = path.read_bytes()
            with self.assertRaises(ValueError):
                report.write(path, {}, [{"value": float("nan")}], {"clean": True})
            self.assertEqual(path.read_bytes(), original)
            report.write(path, {}, [], {"clean": True})
            self.assertTrue(json.loads(path.read_text(encoding="utf8"))["summary"]["clean"])
            self.assertEqual(list(path.parent.iterdir()), [path])

    def test_wire_protocol(self):
        self.assertEqual(protocol.responses("0 ok -\n1 error cf80", 2), [("ok", ""), ("error", "π")])
        for data in ("", "0 ok -", "1 ok -\n0 ok -", "0 ok -\n0 ok -",
                     "0 ok -\n1 skip -", "0 ok -\n1 ok zz", "0 ok -\n1 ok -\n2 ok -"):
            with self.subTest(data=data), self.assertRaises(ValueError):
                protocol.responses(data, 2)
        with self.assertRaises(ValueError):
            protocol.responses("", 0)
        request = protocol.request(0, dict(kind="specified", declarations='π:"\\\n"\0'))
        self.assertEqual(len(request.splitlines()), 1)
        self.assertEqual(bytes.fromhex(request.split()[3]).decode(), 'π:"\\\n"\0')

    def test_pin_verification(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)
            (path / ".git").mkdir()
            (path / "test").write_bytes(b"changed")
            with patch.object(corpus, "git", side_effect=[
                    corpus.TREE.encode(), b"100644 blob abcd\ttest\0"]):
                with self.assertRaisesRegex(ValueError, "content mismatch"):
                    corpus.verify(path)

    def test_reference_is_not_an_extra_test(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)
            files = {"a.html": '<link href="r.html" rel="match">',
                     "r.html": "", "b.html": "", "test-ref.html": "testharness.js"}
            for name, body in files.items():
                (path / name).write_text(body, encoding="utf-8")
            records = inventory.inventory(path, files)
            self.assertEqual([r["type"] for r in records.values()],
                             ["reftest", "reference", "unclassified", "testharness"])

    def test_no_vacuous_success(self):
        def clean(rows, cases, extract=False):
            files = {str(i): dict(selected=True, type="testharness", status=status)
                     for i, status in enumerate(rows)}
            checks = [dict(kind="valid", status=status, reason="test") for status in cases]
            return report.summarize(files, checks, "all", "*", extract)["clean"]
        self.assertTrue(clean(["adapted"], ["passed"]))
        self.assertFalse(clean([], []))
        self.assertFalse(clean(["adapted"], []))
        self.assertFalse(clean(["adapted"], ["passed"], True))
        for status in ("unadapted", "failed", "not-run", "unsupported"):
            self.assertFalse(clean(["adapted", status], ["passed"]))
            self.assertFalse(clean(["adapted"], ["passed", status]))
        files = {"x": dict(selected=True)}
        grid_wpt.finish(files, [dict(file="x", status=s) for s in ("passed", "failed", "unsupported")])
        self.assertEqual(files["x"]["status"], "failed")

    def test_filtered_or_incomplete_inventory_is_not_full_acceptance(self):
        cases = [dict(kind="valid", status="passed")]
        files = {"a": dict(selected=True, type="testharness", status="adapted")}
        def accepted(suite="all", pattern="*"):
            return report.summarize(files, cases, suite, pattern, False)["full_inventory_accepted"]
        self.assertTrue(accepted())
        self.assertFalse(accepted("harness"))
        self.assertFalse(accepted(pattern="a"))
        files["b"] = dict(type="unclassified")
        self.assertFalse(accepted())
        files["b"]["type"] = "reference"
        self.assertTrue(accepted())

    def test_no_failed_or_unparseable_reference_is_a_pass(self):
        case = dict(kind="animation", expected=["10px"])
        for refs in ([], [("error", "10px")], [("ok", "")]):
            self.assertEqual(evaluate.compare(case, ("ok", "10px"), refs)["status"], "failed")
        self.assertEqual(evaluate.compare(case, ("error", "10px"), [])["status"], "failed")
        self.assertEqual(evaluate.compare(case, ("ok", "10.0001px"), [("ok", "10px")])["status"],
                         "passed")
        self.assertEqual(evaluate.compare(case, ("ok", "2px"), [("ok", "2px")])["status"],
                         "failed")
        self.assertEqual(evaluate.animation_value("[ a ] calc(-2px + 50%)"), "[a] calc(50% - 2px)")
        self.assertEqual(evaluate.animation_value("calc(20px + -10%)"), "calc(-10% + 20px)")

    def test_layout_is_measured_natively(self):
        self.assertNotIn("getBoundingClientRect", cascade.SCRIPT)
        self.assertNotIn("offsetWidth", cascade.SCRIPT)
        self.assertIn("CSSOM exposed used geometry", cascade.SCRIPT)
        self.assertNotIn("</script><img", cascade.page([{"text": "</script><img"}]))
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "a.html"
            path.write_text("""<body onload="checkLayout('.x')">
                              <div class=x onclick="bad()" data-expected-width=40></div>""")
            fixture = Fixture(path, Path(folder))
            self.assertNotIn("onclick", fixture.stages()[0][1][0]["attrs"])
        case = dict(checks=[dict(key="width", value=40, index=0, mode="offset")])
        for actual, status in [(40.49, "passed"), (40.50, "failed")]:
            value = f"0 0 {actual} 4:0 0 0 0 0 0 0 0"
            self.assertEqual(geometry.compare_bounds(case, value)["status"], status)
        for bad in ["0 0 40 4", "0 0 nan 4:0 0 0 0 0 0 0 0", ""]:
            with self.assertRaises(ValueError):
                geometry.compare_bounds(case, bad)

    def test_adapter_modules_have_separate_owners(self):
        folder = ROOT / "scripts/dev/grid_wpt_support"
        for module in ("corpus", "protocol", "native_session", "evaluate", "report", "inventory", "pinned_manifest", "visual_pairs", "fixtures", "layout_first_line",
                       "lanes_frames", "lanes_series", "track_diagrams", "track_frames", "reftest_sources",
                       "parsing", "animation", "geometry", "boxes", "measurements", "cascade", "cascade_fonts",
                       "cascade_batches", "cascade_browser",
                       "reftest", "diagram", "pixels", "reference", "definitions", "definition_sources",
                       "definition_minima", "definition_tracks", "crashtests", "backdrop", "counter_frames",
                       "reftest_build", "reftest_documents", "lanes_in_grid", "shared_lane_alignment", "shared_lane_matrix",
                       "lanes_names", "lanes_named_panels", "lanes_invalidation", "paused_tracks",
                       "margin_baseline_proof", "float_baseline_proof", "content_proof", "auto_margin_proof",
                       "justify_baseline_proof", "fallback_baseline_proof", "canvas_proof", "outer_cb_proof",
                       "dominant_baseline_labels", "dominant_baseline_proof", "mixed_baseline_proof", "mixed_baseline_controls",
                       "static_baseline_proof", "static_overflow_proof", "static_image_proof",
                       "shorthand_proof", "cyclic_baseline_proof", "baseline_safety_proof", "lanes_baseline_safety",
                       "scroll_area_proof", "subgrid_area_proof", "export_order_proof",
                       "grid_1_2", "track_proof", "spanning_distribution", "spanning_proof",
                       "definition_replay", "definition_tentative", "definition_limits", "definition_probes", "cssom_replay",
                       "float_diagrams", "image_raster", "sampling", "images", "png",
                       "geometry_offsets", "positioned", "positioned_frames", "wpt_replay",
                       "harness_baseline", "inline_image", "held_diagrams", "harness_dispatch",
                       "harness", "harness_transforms", "harness_sources", "harness_boxes",
                       "parsing_cases", "parsing_legacy", "parsing_fixtures", "parsing_literals",
                       "animation_neutral", "descendants", "flex_items", "style_changes",
                       "alignment_harness", "harness_display", "harness_image_sizes",
                       "harness_subgrid", "inheritance", "relayout", "parsing_detached",
                       "harness_properties", "harness_hit", "block_content", "viewport",
                       "ahem_reference", "stacked_diagrams", "reference_blocks", "reference_labels", "layout_phases",
                       "layout_children", "layout_hosts", "layout_tables", "layout_templates",
                       "layout_position_hosts",
                       "layout_relations", "sizing_probes", "programs", "relayout_mutations",
                       "relayout_text", "harness_item_sizes", "lanes_diagram", "box_lengths",
                       "layout_intrinsic_hosts", "parsing_lanes", "lanes_geometry", "lanes_minima",
                       "lanes_percentages", "relayout_viewport", "lanes_crashtests", "lanes_phases",
                       "table_items", "table_paint", "table_diagrams", "lanes_items", "lanes_subgrid",
                       "lanes_harness", "lanes_getters", "lanes_probes", "table_baselines", "lanes_baselines",
                       "lanes_flex", "lanes_flex_reference", "lanes_flex_space", "lanes_list",
                       "crash_mutations", "crash_containment", "crash_lanes", "crash_table_cell", "lanes_scrollport",
                       "baseline_diagrams",
                       "baseline_reference", "relative_item", "lanes_intrinsic", "paged_grid", "inline_strips",
                       "reftest_hosts", "content_flow", "flex_diagrams", "glyph_partition",
                       "orthogonal_frames", "descendant_image", "lanes_nested", "titled_grid", "external_assets",
                       "lanes_containment", "lanes_containment_resize", "lanes_bitmap", "reftest_paint", "external_hosts",
                       "lanes_alignment", "lanes_alignment_flex", "lanes_alignment_paint", "lanes_positioned_grid",
                       "lanes_alignment_axes", "grid_panels", "panel_reference", "wrapped_diagrams", "positioned_panels", "lanes_blank",
                       "lanes_writing", "position_updates", "inline_panels", "panel_groups", "lanes_resize",
                       "image_changes", "image_margin", "vector_images", "replaced_paint", "first_text",
                       "item_panels", "item_offsets", "item_mutations", "item_resizes", "item_writing", "item_frames",
                       "model_blocks", "model_button", "model_display", "model_empty", "generated_images", "item_scroll_panels",
                       "item_buttons", "item_table", "item_flex", "definition_implicit", "definition_panels",
                       "flex_containers",
                       "definition_programs", "placement_lines",
                       "baseline_panels",
                       "fieldset", "gutter_panels", "shrinkwrap", "ratio_frames",
                       "lanes_flex_bounds", "panel_content", "formatting_context", "lanes_alignment_padded",
                       "lanes_canvas", "lanes_quirks", "lanes_visual_source", "lanes_visual", "lanes_visual_paint",
                       "lanes_contained_panels", "lanes_contained_paint", "lanes_repeat", "lanes_repeat_panels",
                       "lanes_repeat_scroll", "lanes_baseline_lines", "lanes_baseline_flex", "lanes_baseline_panels",
                       "lanes_baseline_ink", "lanes_baseline_query", "lanes_baseline_writing", "lanes_baseline_subgrid",
                       "lanes_baseline_intrinsic", "lanes_baseline_gallery", "lanes_baseline_floats",
                       "algorithm_layout", "algorithm_sources", "algorithm_prose", "algorithm_diagrams",
                       "subgrid_panels", "subgrid_templates", "subgrid_orthogonal", "subgrid_baselines", "subgrid_button",
                       "subgrid_cards", "alignment_content", "alignment_exports", "alignment_root", "alignment_container",
                       "lanes_viewport", "lanes_scroll", "lanes_offsets", "layout_labels", "layout_flex_rows",
                       "layout_nested_baselines", "retained_blocks", "nested_blocks", "captioned_blocks",
                       "lanes_shared_sizes", "reftest_lane_hosts",
                       "layout_atomic_baselines", "glyph_paint", "layout_grid_model", "grid_model_paint", "layout_scroll_frames",
                       "document_scroll", "grid_scroll", "scroll_columns", "scroll_edges", "scroll_iframes",
                       "abspos_frames", "abspos_changes", "abspos_static", "abspos_writing",
                       "lanes_position", "lanes_position_panels", "lanes_position_changes", "lanes_position_wrapped",
                       "lanes_placement", "lanes_placement_names", "lanes_placement_stacks", "lanes_placement_text",
                       "lanes_placement_tolerance", "lanes_placement_strips",
                       "lanes_item_panels", "lanes_item_images",
                       "lanes_track_images", "lanes_track_panels",
                       "lanes_alignment_positioned", "lanes_alignment_content", "lanes_alignment_sizes",
                       "lanes_alignment_reverse", "lanes_alignment_controls", "lanes_gap",
                       "lanes_overflow_source", "lanes_overflow", "lanes_roots",
                       "lanes_order", "lanes_nested_scroll",
                       "lanes_reverse", "lanes_reverse_strips",
                       "item_scroll", "scroll_paint", "scrolled_grid", "subgrid_scroll", "window_scroll",
                       "layout_scroll_offsets", "reftest_edges", "reftest_header", "reftest_resize"):
            self.assertTrue((folder / f"{module}.py").is_file())
        self.assertTrue((folder / "check_layout_host.js").is_file())
        self.assertTrue((folder / "definition_host.js").is_file())
        self.assertTrue((folder / "cssom_host.js").is_file())
        self.assertTrue((folder / "inheritance_host.js").is_file())
        self.assertTrue((folder / "lanes_subgrid_host.js").is_file())
        self.assertTrue((folder / "lanes_viewport_host.js").is_file())
        self.assertTrue((folder / "lanes_scroll_host.js").is_file())
        driver = Path(grid_wpt.__file__).read_text()
        self.assertNotIn("def extract(", driver)
        self.assertLess(len(driver.splitlines()), 120)
        for path in folder.glob("*.py"):
            self.assertLessEqual(len(path.read_text(encoding="utf-8").splitlines()), 220, path)


if __name__ == "__main__":
    unittest.main()
