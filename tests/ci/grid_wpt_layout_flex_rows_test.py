"""A dimension check after a forced initial flexible-track layout."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, geometry, layout_flex_rows, protocol
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class FlexibleRowsTest(unittest.TestCase):
    def test_preserve_both_states_but_no_authored_expectations(self):
        before = dict(kind="geometry", declarations="display:grid;grid-template-rows:1fr",
                      context={"width": 41}, checks=[dict(index=1, key="height", value=321)], children=[{}])
        after = dict(before, context={"width": 41, "height": 63})
        result = layout_flex_rows.transition(before, after)
        self.assertEqual((result["to"], result["context"]), ("auto\x1e63", {"width": 41}))
        self.assertEqual(layout_flex_rows.transition(after, before)["to"], "63\x1eauto")
        wire = protocol.request(0, result)
        self.assertNotIn("321", wire)
        before["checks"][0]["value"] = 911
        self.assertEqual(wire, protocol.request(0, layout_flex_rows.transition(before, after)))
        for bad in (before, dict(after, children=[]), dict(after, checks=[]),
                    dict(after, context={"width": 10, "height": 63}),
                    dict(after, context={"width": 41, "height": 0})):
            with self.assertRaises(ValueError):
                layout_flex_rows.transition(before, bad)

    def test_unknown_script_does_not_enter_the_swap_host(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / layout_flex_rows.NAME
            path.parent.mkdir()
            path.write_text('<hr><div data-expected-height="8"></div>')
            result, = geometry.collect(Path(tmp), [layout_flex_rows.NAME], object())[layout_flex_rows.NAME]
            self.assertEqual(result["kind"], "unsupported")
            self.assertIn("unreviewed", result["reason"])

    @unittest.skipUnless((GRID / layout_flex_rows.NAME).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_two_grids_use_computed_constraints_not_ancestor_height(self):
        name = layout_flex_rows.NAME
        a, b = geometry.collect(GRID, [name], cascade.browser_path())[name]
        for c in (a, b):
            self.assertEqual(c["property"], "height-swap")
            self.assertEqual(c["context"], {"width": 10})
            self.assertEqual((c["phases"], len(c["checks"])), (2, 4))
        self.assertEqual(a["to"].split("\x1e"), ["auto", "90.0"])
        self.assertEqual(b["to"].split("\x1e"), ["90.0", "auto"])


if __name__ == "__main__":
    unittest.main()
