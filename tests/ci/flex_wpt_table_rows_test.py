"""The table host must not turn unmeasured descendants into passing checks."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support.geometry_atoms import atomic_runs
from flex_wpt_support.geometry_table import table_inputs


class TableRowsTests(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(tag=tag, text="", attrs={}, parent=parent)
                      for tag, parent in zip(("table", "caption", "tr", "td", "span"), (-1, 0, 0, 2, 3))]
        self.nodes[0].update(zero_spacing=True, attrs={"data-offset-y": "987"})
        self.nodes[1]["text"] = "above"
        em = {"font-size": "12px", "line-height": "0px"}
        self.styles = [dict(display="table", selected=True), dict(display="table-caption", height="16px"),
                       dict(display="table-row"), dict(em, display="table-cell"),
                       dict(em, display="inline-block", width="12px", height="12px")]

    def test_input_keeps_cells_not_expected_offsets(self):
        nodes, css = atomic_runs(self.nodes, self.styles, "")
        self.assertEqual([n["tag"] for n in nodes], ["table", "caption", "tr", "td"])
        table, cell = {}, {}
        table_inputs(table, nodes[0], css[0]["display"])
        table_inputs(cell, nodes[3], css[3]["display"])
        self.assertEqual(table, dict(table_series=True, table_role=1, table_spacing=0))
        self.assertEqual(cell, dict(table_role=2, cell_atom_lines=1, cell_atom_em=12))

    def test_unsupported_caption_and_mixed_content(self):
        self.nodes[1]["attrs"]["data-expected-height"] = "16"
        with self.assertRaises(ValueError):
            atomic_runs(self.nodes, self.styles, "")
        self.nodes[1]["attrs"].clear()
        self.nodes[3]["text"] = "must not disappear"
        with self.assertRaises(ValueError):
            atomic_runs(self.nodes, self.styles, "")

    def test_reject_unmeasured_atom(self):
        self.styles[4]["height"] = "13px"
        with self.assertRaises(ValueError):
            atomic_runs(self.nodes, self.styles, "")
