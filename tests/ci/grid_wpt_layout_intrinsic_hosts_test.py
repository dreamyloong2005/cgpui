"""The native Grid, not data-expected values, sizes a single-child intrinsic host."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import boxes, layout_hosts, layout_intrinsic_hosts, protocol


def div(parent, **attrs):
    return dict(tag="div", parent=parent, text="", attrs=attrs, line=2)


def probe(expected="19"):
    nodes = [div(-1), div(0), div(1, **{"data-expected-width": expected})]
    styles = [{"width": "fit-content"},
              {"display": "grid", "grid-template-columns": "20% 80%", "selected": True,
               "width": "calc(30% + 20px)", "height": "calc(20% + 30px)"},
              {"width": "100%", "height": "100%"}]
    return nodes, styles


class IntrinsicHostTest(unittest.TestCase):
    def test_cyclic_size_is_measured_then_resolved_by_native_parent(self):
        nodes, styles = probe()
        row, = layout_hosts.cases(nodes, styles)
        self.assertEqual(row["kind"], "geometry")
        self.assertIn("inline-size:fit-content", row["declarations"])
        self.assertEqual(row["context"], {"available_width": 784})
        grid, = row["children"]
        self.assertEqual(grid["declarations"], "width:calc(30% + 20px)")
        self.assertIn("grid-template-columns:20% 80%", grid["template"])
        self.assertNotIn("height_percent", grid)
        self.assertEqual(row["checks"][0]["index"], 2)
        self.assertEqual(styles, probe()[1])
        changed, = layout_hosts.cases(*probe("207"))
        self.assertEqual(protocol.request(0, row), protocol.request(0, changed))

    def test_intrinsic_keyword_is_logical_and_does_not_force_the_cross_axis(self):
        for mode in ("horizontal-tb", "vertical-rl", "vertical-lr"):
            for keyword in ("min-content", "max-content"):
                parent = {"writing-mode": mode, "width": keyword, "height": keyword}
                child = {"writing-mode": mode, "display": "grid", "float": "left",
                         "grid-template-columns": "minmax(12px, 48px)", "selected": True}
                nodes = [div(-1), div(0, **{"data-expected-width": "12"})]
                row, = layout_hosts.cases(nodes, [parent, child])
                self.assertIn("inline-size:" + keyword, row["declarations"])
                self.assertNotIn("block-size:", row["declarations"])
                self.assertNotIn("height", row["context"])
                self.assertNotIn("width", row["context"])

    def test_nontrivial_host_or_child_cannot_be_collapsed(self):
        for change in ("sibling", "host-padding", "mixed-mode", "host-metric", "offset"):
            nodes, styles = probe()
            if change == "sibling":
                nodes.append(div(0))
                styles.append({})
            elif change == "host-padding":
                styles[0]["padding-right"] = "5px"
            elif change == "mixed-mode":
                styles[1]["writing-mode"] = "vertical-rl"
            elif change == "host-metric":
                nodes[0]["attrs"]["data-expected-height"] = "28"
            else:
                styles[1]["position"] = "absolute"
            self.assertEqual(layout_intrinsic_hosts.intrinsic_hosts(nodes, styles), styles)

    def test_definite_external_block_supplies_the_two_physical_bases(self):
        style = probe()[1][1]
        result = boxes.root_box(style, {"width": "300px", "height": "450px"})
        self.assertEqual(result, dict(width=110, height=120))
        with self.assertRaises(ValueError):
            boxes.root_box(style, {"width": "300px"})

    def test_padded_intrinsic_host_keeps_cyclic_insets_and_separate_bounds(self):
        nodes = [div(-1, **{"data-expected-width": "700"}), div(0, **{"data-expected-width": "400"}),
                 div(1, **{"data-offset-x": "55"})]
        parent = {"width": "min-content"}
        child = {"display": "grid", "position": "relative", "selected": True,
                 "box-sizing": "border-box", "max-width": "290px", "max-height": "250px",
                 "grid-template-columns": "repeat(auto-fill, 75px)",
                 "grid-template-rows": "repeat(auto-fill, 35px)", "width": "max-content"}
        child.update({"padding-" + k: "calc(17% + 3px)" for k in ("left", "right", "top", "bottom")})
        styles = [parent, child, {"grid-column-start": "-2"}]
        row, = layout_hosts.cases(nodes, styles)
        self.assertEqual([c["index"] for c in row["checks"]], [0, 1, 2])
        self.assertEqual(row["checks"][-1]["relative_to"], 1)
        grid, = row["children"]
        self.assertEqual(grid["max_width"], 290)
        self.assertIn("inline-size:max-content", grid["template"])
        self.assertIn("padding-left:calc(17% + 3px)", grid["declarations"])
        self.assertNotIn("width", grid)
        child["width"] = "150px"
        other, = layout_hosts.cases(nodes, styles)
        grid, = other["children"]
        self.assertEqual((grid["min_width"], grid["max_width"]), (150, 150))
        child["border-top-width"] = "4px"
        self.assertEqual(layout_intrinsic_hosts.intrinsic_hosts(nodes, styles), styles)

    def test_floated_intrinsic_host_keeps_min_and_max_as_distinct_native_constraints(self):
        nodes = [div(-1), div(0, **{"data-expected-width": "97"})]
        grid = {"display": "grid", "selected": True, "min-width": "max-content",
                "max-width": "min-content", "margin-left": "3px", "padding-left": "2px",
                "border-left-width": "5px", "border-left-style": "dashed"}
        style = {"float": "left", "width": "min-content"}
        row, = layout_hosts.cases(nodes, [style, grid])
        self.assertEqual(row["kind"], "geometry")
        self.assertIn("min-inline-size:max-content", row["declarations"])
        self.assertIn("max-inline-size:min-content", row["declarations"])
        self.assertIn(";inline-size:min-content", row["declarations"])
        self.assertEqual(row["context"]["padding_left"], 2)
        self.assertEqual(row["checks"][0]["adjust"], 5)
        self.assertNotIn("width", row["context"])
        grid["margin-left"] = "10%"
        bad, = layout_hosts.cases(nodes, [style, grid])
        self.assertEqual(bad["kind"], "unsupported")

    def test_physical_limits_follow_the_grid_writing_mode(self):
        for mode in ("vertical-lr", "vertical-rl"):
            grid = {"display": "grid", "selected": True, "writing-mode": mode,
                    "min-width": "min-content", "max-height": "max-content", "min-height": "9px"}
            row, = layout_hosts.cases([div(-1, **{"data-expected-width": "12"})], [grid])
            self.assertIn("min-block-size:min-content", row["declarations"])
            self.assertIn("max-inline-size:max-content", row["declarations"])
            self.assertEqual(row["context"]["min_height"], 9)

    def test_ahem_inherited_through_a_textless_min_content_wrapper(self):
        font = {"font-size": "10px", "font-family": "Ahem", "line-height": "10px"}
        nodes = [div(-1), div(0, **{"data-expected-height": "400"}), div(1)]
        nodes[-1]["text"] = "XXXX XX X"
        styles = [dict(font, width="min-content", height="min-content"),
                  {**font, "display": "grid", "grid-template-columns": "1fr", "selected": True}, font]
        row, = layout_hosts.cases(nodes, styles)
        self.assertIn("inline-size:min-content", row["declarations"])
        self.assertNotIn("block-size:", row["declarations"])
        self.assertEqual(row["context"], {"em": 10})
        run, = row["children"]
        self.assertEqual((run["min_content"], run["max_content"], run["line_height"]), (40, 90, 10))
        nodes[0]["text"] = "other content"
        self.assertEqual(layout_intrinsic_hosts.intrinsic_hosts(nodes, styles), styles)


if __name__ == "__main__":
    unittest.main()
