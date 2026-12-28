"""Nested block and atomic line measurement preserves the WPT oracle boundary."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support.corpus import CACHE
from flex_wpt_support.geometry import cases, collect
from flex_wpt_support.geometry_boxes import native_box
from flex_wpt_support.geometry_svg import svg_root
from flex_wpt_support.protocol import requests
from grid_wpt_support.cascade import browser_path


def node(tag, parent, **attrs):
    return dict(tag=tag, parent=parent, text="", line=1, attrs=attrs)


def atomic():
    items = [node("div", -1), node("div", 0, **{"data-offset-y": "10"}), node("span", 1),
             node("br", 1), node("span", 1)]
    css = {"line-height": "0px", "font-size": "16px"}
    atom = dict(css, display="inline-block", width="16px", height="16px")
    styles = [{"display": "flex", "position": "relative"}, dict(css, selected=True),
              atom, dict(css, display="inline"), dict(atom)]
    items[1].update(text="\0", offsets=[0, 0, 1])
    return dict(nodes=items, selector="div > div"), styles


class GeometryHosts(unittest.TestCase):
    def test_atomic_metrics_do_not_leak_offsets(self):
        source, styles = atomic()
        a, = cases("atoms", source, styles)
        source["nodes"][1]["attrs"]["data-offset-y"] = "20"
        b, = cases("atoms", source, styles)
        self.assertEqual(requests(a), requests(b))
        self.assertEqual(b["counts"], [2])
        leaf, = b["boxes"][0]["children"]
        self.assertEqual(leaf["inline_atom_em"], 16)
        self.assertEqual(leaf["atom_lines"], 2)
        self.assertNotIn("height", leaf)
        self.assertEqual(b["expected"][0]["value"], 20)

    def test_cannot_fold_measured_or_styled_atoms(self):
        source, styles = atomic()
        source["nodes"][2]["attrs"]["data-offset-y"] = "99"
        with self.assertRaisesRegex(ValueError, "mixed inline"):
            cases("atoms", source, styles)
        source, styles = atomic()
        styles[2]["margin-bottom"] = "1px"
        with self.assertRaisesRegex(ValueError, "mixed inline"):
            cases("atoms", source, styles)

    def test_grid_declarations_are_sent_to_native_host(self):
        source = dict(nodes=[node("div", -1), node("div", 0, **{"data-expected-height": "30"}),
                             node("div", 1)], selector=".grid")
        styles = [{"display": "flex"}, {"display": "grid", "selected": True,
                  "grid-template-rows": "30px", "align-items": "last baseline"}, {"align-self": "start"}]
        row, = cases("grid", source, styles)
        host, = row["boxes"][0]["children"]
        self.assertTrue(host["grid"])
        self.assertIn("grid-template-rows:30px", host["style"])
        self.assertNotIn("height", host)
        self.assertEqual(host["children"], [{"style": "align-self:start", "grid_item": True}])
        styles[2]["display"] = "flex"
        with self.assertRaisesRegex(ValueError, "block grid item"):
            cases("grid", source, styles)

    def test_intrinsic_constraint_keywords_and_containment_remain_distinct(self):
        source = dict(nodes=[node("div", -1, **{"data-expected-width": "50"}), node("div", 0)],
                      selector=".flex")
        css = {"display": "flex", "selected": True, "min-width": "fit-content", "width": "10px",
               "max-height": "max-content", "max-width": "min-content"}
        row, = cases("intrinsic", source, [css, {"contain": "strict"}])
        box, = row["boxes"]
        self.assertEqual(box["available_width"], 784)
        self.assertNotIn("min_width", box)
        self.assertTrue(box["min_width_fit_content"])
        self.assertTrue(box["max_height_max_content"])
        self.assertTrue(box["max_width_min_content"])
        self.assertTrue(box["children"][0]["contain_strict"])

    def test_svg_viewbox_is_not_a_natural_css_size(self):
        svg, attrs = node("svg", 0), {"xmlns": "http://www.w3.org/2000/svg"}
        svg_root(svg, dict(attrs, viewbox="0 0 120 30"))
        box = native_box(svg, {}, {"display": "flex"}, False)
        self.assertTrue(box["svg_ratio_only"])
        self.assertEqual(box["image_width"] / box["image_height"], 4)
        self.assertNotIn("width", box)
        svg_root(svg, attrs)
        self.assertTrue(svg["image"]["svg_no_ratio"])
        self.assertNotIn("svg_ratio_only", svg["image"])
        with self.assertRaisesRegex(ValueError, "viewBox"):
            svg_root(svg, dict(attrs, viewbox="0 0 -12 20"))

    def test_pinned_atomic_variants_if_fetched(self):
        root, browser = CACHE / "upstream/css/css-flexbox", browser_path()
        if not root.is_dir() or not browser:
            self.skipTest("requires pinned corpus and CSS cascade browser")
        expected = {"multicol": 6, "fieldset": 2, "line-clamp": 12, "grid": 6, "overflow": 6}
        names = {f"alignment/flex-align-baseline-{host}-00{i}{'.tentative' if host == 'line-clamp' else ''}.html":
                 count for host, count in expected.items() for i in range(1, 4)}
        names["alignment/flex-align-baseline-line-clamp-001.tentative.html"] += 1
        rows = collect(root, list(names), browser)
        self.assertEqual(set(rows), set(names))
        for name, count in names.items():
            with self.subTest(name=name):
                self.assertEqual(len(rows[name]), count)
                self.assertEqual(sum(len(c["expected"]) for c in rows[name]), 2 * count)


if __name__ == "__main__":
    unittest.main()
