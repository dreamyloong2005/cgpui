"""The initial order/declarations and real mutation must reach native layout."""
import sys
from pathlib import Path
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import lanes_invalidation as edits
from grid_wpt_support.corpus import CACHE


class Retained(unittest.TestCase):
    def test_reorder_uses_source_order_and_targets_unique_child(self):
        nodes = [dict(tag="div", attrs=dict(id=x)) for x in ("gridLanes", None, "c", "b")]
        def build(*args, **kwargs):
            return dict(context={}, children=[{}, {"declarations": "grid-column:span 2"}, {}])
        def read():
            return edits.request(nodes, [], [], [], "ref", "insert-before", False, build)
        row = read()
        self.assertEqual(row["children"][1]["declarations"], "grid-column:span 2")
        self.assertEqual(row["context"], dict(move_child=2, before_child=1))
        nodes[1]["attrs"]["id"] = "b"
        with self.assertRaises(ValueError):
            read()

    @unittest.skipUnless((CACHE / "upstream/css/css-grid").is_dir(), "requires local WPT cache")
    def test_read_changes_and_reject_new_scripts(self):
        grid = CACHE / "upstream/css/css-grid"
        for path, edit in ((edits.MOVE, "insert-before"), (edits.PACK, "grid-lanes-pack:dense"),
                           (edits.DIRECTION, "grid-lanes-direction:row"),
                           (edits.TOLERANCE, "fit-tolerance:infinite")):
            self.assertEqual(edits.source(grid/path, grid)["lane_edit"], edit)
            with tempfile.TemporaryDirectory() as tmp:
                target = Path(tmp)/path
                target.parent.mkdir(parents=True)
                target.write_bytes((grid/path).read_bytes() + b"<script>update()</script>")
                with self.assertRaises(ValueError):
                    edits.source(target, Path(tmp))
