"""Verify live table mutations, negative layer exposure and control metadata."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import flow_table_boxes, flow_table_source, flow_table_paint


class TableEvents(unittest.TestCase):
    def test_width_class_only_after_the_flush(self):
        tree = [dict(tag="table", attrs={"id": "cell", "class": "small"})]
        script = 'document.body.offsetHeight;document.getElementById("cell").classList.add("wide");'
        last = flow_table_source._update(script, tree)
        self.assertEqual(tree[0]["attrs"]["class"], "small")
        self.assertEqual(last[0]["attrs"]["class"], "small wide")
        with self.assertRaisesRegex(ValueError, "additional"):
            flow_table_source._update(script + "ignored();", tree)
        with self.assertRaisesRegex(ValueError, "flush"):
            flow_table_source._update(script.replace("offsetHeight", "id"), tree)

    def test_hidden_label_is_only_occluded_inside_opaque_cover(self):
        items = [dict(parent=-1, fill=0x008000, edges={}),
                 dict(parent=0, fill=0xff1493, edges={}, behind=True),
                 dict(parent=1, fill=None, edges={}, label=dict(text="FAIL"))]
        layer = dict(ink=items, gap=0)
        frames = [[0, 0, 80, 40], [0, 0, 80, 40], [45, 0, 35, 18]]
        ink, labels = flow_table_paint.page([layer], [frames])
        self.assertFalse(labels)
        self.assertEqual(ink[-1][-1], 0x008000)
        frames[-1][0] += 1
        self.assertEqual(flow_table_paint.page([layer], [frames])[1][0]["text"], "FAIL")
        items[2]["advance"] = 0
        self.assertEqual(flow_table_paint.page([layer], [frames], [33])[1], [])
        self.assertEqual(flow_table_paint.page([layer], [frames], [35])[1][0]["text"], "FAIL")
        altered = deepcopy(layer)
        altered["ink"][0]["fill"] = None
        with self.assertRaises(ValueError):
            flow_table_paint.page([altered], [frames])

    def test_text_cell_has_no_principal_child_before_display_change(self):
        tree = [dict(tag="div", parent=p, attrs={}, text="", default_family="Arial") for p in (-1, 0, 1, 2)]
        tree[3].update(text="FAIL\xa0", attrs={"id": "child"})
        script = 'document.body.offsetTop;document.getElementById("child").style.display = "block";'
        final = flow_table_source._update(script, tree)
        self.assertEqual(final[-1]["style_changes"], [("display", "block")])
        styles = [dict(display="flex", width="100px"), dict(display="table"), dict(display="table-cell")]
        first, _ = flow_table_boxes.build(dict(start=0, nodes=tree), styles+[dict(display="none")])
        last, _ = flow_table_boxes.build(dict(start=0, nodes=final), styles+[{}])
        self.assertNotIn("children", first[0]["children"][0]["children"][0])
        leaf = last[0]["children"][0]["children"][0]["children"][0]
        self.assertEqual([leaf[f"text_char_{i}"] for i in range(5)], list(map(ord, "FAIL ")))
