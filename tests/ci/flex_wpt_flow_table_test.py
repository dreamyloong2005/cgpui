"""Table-control input boundaries and independent native comparisons."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import flow_table, flow_table_boxes, flow_table_source, flows, protocol


def nodes(*parents):
    return [dict(tag="div", parent=p, attrs={}, text="", default_family="Arial") for p in parents]


class TableControls(unittest.TestCase):
    def test_row_and_percentage_cell_retained_with_a_native_text_run(self):
        tree = nodes(-1, 0, 1, 2)
        tree[-1].update(tag="td", text="\xa0")
        css = [dict(display="flex", width="200px"), dict(display="table"), dict(display="table-row"),
               dict(display="table-cell", width="100%")]
        boxes, layers = flow_table_boxes.build(dict(nodes=tree, start=0), css)
        table = boxes[0]["children"][0]
        row = table["children"][0]
        cell = row["children"][0]
        self.assertEqual([item["table_role"] for item in [table, row, cell]], [1, 5, 2])
        self.assertEqual(cell["width_percent"], 100)
        self.assertNotIn("width", cell)
        self.assertTrue(cell["children"][0]["text_nbsp"])
        self.assertEqual(len(layers[0]["ink"]), 5)

    def test_fixed_layout_from_class_keeps_percentage(self):
        tree = nodes(-1, 0, 1)
        tree[2]["attrs"]["class"] = "tbl"
        flow_table_source._table_rules(tree, ".tbl { display: table; table-layout:fixed; }")
        boxes, _ = flow_table_boxes.build(dict(nodes=tree, start=0),
            [dict(display="flex", width="300px"), {}, dict(display="table", width="100%")])
        item = boxes[0]["children"][0]["children"][0]
        self.assertTrue(item["table_fixed"])
        self.assertEqual(item["width_percent"], 100)
        self.assertNotIn("width", item)
        with self.assertRaises(ValueError):
            flow_table_source._table_rules(tree, ".other { table-layout:auto; }")

    def test_independent_controls_catch_opaque_overflow_and_lost_cells(self):
        css = [dict(display="flex", width="60px"),
               {"display": "table", "background-color": "rgb(0, 128, 0)"}]
        boxes, layers = flow_table_boxes.build(dict(nodes=nodes(-1, 0), start=0), css)
        test = dict(kind="flows", boxes=boxes*2, layers=layers, expected=deepcopy(layers),
                    comparison="table-control-rgb")
        result = [[[0, 0, 60, 20], [0, 0, 80, 20]], [[0, 0, 60, 20], [0, 0, 80, 20]]]
        self.assertEqual(flows.compare(test, result)["status"], "passed")
        result[0][1][2] += 1
        self.assertEqual(flows.compare(test, result)["differing_pixels"], 20)
        commands = protocol.requests(test)
        test["expected"][0]["ink"][1]["fill"] = 0
        self.assertEqual(protocol.requests(test), commands)
        result[0].pop()
        self.assertEqual(flows.compare(test, result)["status"], "failed")

    def test_reference_link_must_be_unique_and_local(self):
        path = Path("table-flex-item-borders-001.html")
        row = dict(type="reftest", urls=["/css/css-flexbox/" + path.name],
                   references=[["/css/css-flexbox/other.html", "=="]], variants=[dict(metadata={})])
        self.assertEqual(flow_table.collect(path, row, None)[0]["kind"], "unsupported")
        row["references"] *= 2
        self.assertEqual(flow_table.collect(path, row, None)[0]["kind"], "unsupported")
