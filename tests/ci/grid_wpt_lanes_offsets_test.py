"""Exercise lane subgrid offset collection without evaluating a driver script."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, geometry, protocol

NAME = "grid-lanes/subgrid/grid-subgridded-to-grid-lanes/row-subgrid-placement-invalidation-001.html"
SOURCE = """
<div id="grid-lanes"><div id="subgrid"><div id="item" data-offset-y="37"></div></div></div>
<script>
"use strict";
let grid_lanes = document.getElementById("grid-lanes");
let item = document.getElementById("item");
let item_offset = item.offsetTop;
grid_lanes.style.gridTemplateRows = "1fr [a] auto [b]";
item_offset = item.offsetTop;
checkLayout("#item");
</script>
"""


class LaneOffsetsTest(unittest.TestCase):
    def collect(self, page, flush=True, **extras):
        def compute(inputs, browser):
            before, after = inputs
            self.assertNotIn("style_changes", before["nodes"][0])
            self.assertNotIn("item.offsetTop", cascade.page(inputs))
            tracks = "grid-template-rows"
            self.assertEqual(after["nodes"][0]["style_changes"], [(tracks, "1fr [a] auto [b]")])
            wrapper = [{}, {"margin-" + edge: "0px" for edge in ("left", "right", "top", "bottom")} if flush else {}]
            return [[{"display": "grid-lanes", "height": "58px", tracks: value, "wrapper": wrapper},
                     {"display": "grid", tracks: "subgrid", "grid-row-start": "1", "grid-row-end": "-1"},
                     {"height": "19px", "border-top-width": "2px", "selected": True, "grid-row-start": "a",
                      "grid-row-end": "b", **extras}] for value in ("[a] auto [b] 1fr", "1fr [a] auto [b]")]

        with tempfile.TemporaryDirectory() as folder, patch.object(cascade, "computed_styles", side_effect=compute):
            path = Path(folder) / NAME
            path.parent.mkdir(parents=True)
            path.write_text(page, encoding="utf8")
            row, = geometry.collect(Path(folder), [NAME], object())[NAME]
            return row

    def test_reuses_child_and_omits_expected_geometry(self):
        row = self.collect(SOURCE)
        self.assertTrue(row["context"]["lane_feedback"])
        self.assertTrue(row["context"]["lane_rows"])
        self.assertEqual(row["layout_replay"], "inert-snapshot")
        self.assertEqual(row["declarations"], "display:grid-lanes;grid-template-rows:[a] auto [b] 1fr")
        self.assertEqual(row["to"], "display:grid-lanes;grid-template-rows:1fr [a] auto [b]")
        child, = row["children"]
        self.assertEqual(child["template"], "display:grid;grid-template-rows:subgrid")
        self.assertEqual(child["children"][0]["padding_top"], 2)
        self.assertEqual(row["checks"][0]["index"], 2)
        self.assertEqual(row["checks"][0]["key"], "y")
        other = self.collect(SOURCE.replace('"37"', '"999"'))
        self.assertNotEqual(row["checks"], other["checks"])
        self.assertEqual(protocol.request(0, row), protocol.request(0, other))

    def test_unknown_mutations_or_offset_origins_are_not_approximated(self):
        for page in (SOURCE.replace("offsetTop", "offsetLeft"), SOURCE.replace("Rows", "Columns"),
                     SOURCE.replace("</script>", "unexpected();</script>"), SOURCE.replace('id="item"', 'id="other"')):
            with self.subTest(page=page):
                self.assertEqual(self.collect(page)["kind"], "unsupported")
        self.assertEqual(self.collect(SOURCE, flush=False)["kind"], "unsupported")
        self.assertEqual(self.collect(SOURCE, position="absolute")["kind"], "unsupported")


if __name__ == "__main__":
    unittest.main()
