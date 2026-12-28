"""Fixed atomic block-axis baseline probes; no measured boxes on the input wire."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import geometry, layout_atomic_baselines, protocol
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
NAMES = list(layout_atomic_baselines.DIGESTS)


class AtomicHostTest(unittest.TestCase):
    def test_only_pinned_documents_reach_the_host(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / NAMES[0]
            path.parent.mkdir()
            path.write_bytes(b"<script>throw Error()</script>")
            row, = geometry.collect(Path(tmp), [NAMES[0]], None)[NAMES[0]]
            self.assertEqual(row["kind"], "unsupported")
            self.assertIn("unreviewed", row["reason"])

    def test_atomic_measurements_do_not_read_authored_offsets(self):
        source = (ROOT / "tests/ui/grid_wpt_atomic_baselines.hpp").read_text(encoding="utf8")
        self.assertNotIn("data-offset", source)
        self.assertNotIn("align-items", source)
        self.assertIn("std::max(border, legend)", source)
        self.assertIn("std::max(last,", source)


@unittest.skipUnless((GRID / NAMES[0]).exists(), "pinned WPT cache not populated")
class AtomicProgramTest(unittest.TestCase):
    def test_legend_exclusion_spanners_and_vertical_baselines(self):
        data = geometry.collect(GRID, NAMES, None)
        for name in NAMES:
            field = "fieldset" in name
            vertical = "001" not in name
            self.assertEqual(len(data[name]), 2 if field else 6)
            for i, row in enumerate(data[name]):
                self.assertEqual(row["kind"], "geometry")
                self.assertEqual([c["key"] for c in row["checks"]], ["x" if vertical else "y"] * 2)
                peer, host = row["children"]
                self.assertEqual((host["vertical"], host["vertical_rl"]), (vertical, "002" in name))
                self.assertFalse(any("baseline" in key for key in host))
                if field:
                    self.assertEqual((host["legend_em"], host["fieldset_lines"]), (20, 2))
                    self.assertEqual(peer["inline_atom_em"], 30)
                else:
                    self.assertEqual([host[f"font_{k}"] for k in range(host["column_count"])], [10, 30, 20])
                    self.assertEqual(host.get("leading_lines", 0), 2 if 2 <= i < 4 else 0)
                    self.assertEqual(host.get("trailing_lines", 0), 2 if i >= 4 else 0)

    def test_expectations_are_not_inputs(self):
        src = (GRID / NAMES[0]).read_text(encoding="utf8")
        a = layout_atomic_baselines.extract(src)[0]
        b = layout_atomic_baselines.extract(src.replace('data-offset-y="20"', 'data-offset-y="319"'))[0]
        self.assertNotEqual(a["checks"], b["checks"])
        self.assertEqual(protocol.request(0, a), protocol.request(0, b))
        c = layout_atomic_baselines.extract(src.replace("font-size: 30px", "font-size: 27px"))[0]
        self.assertNotEqual(protocol.request(0, a), protocol.request(0, c))

    def test_unmodelled_content_does_not_create_an_approximate_case(self):
        for col, before, after in ((True, "columns: 3", "columns: 2"),
                                   (True, "column-span: all", "column-span: none"),
                                   (False, "<legend>", '<legend style="position:absolute;">'),
                                   (False, "<span>", "<span>with text"),
                                   (False, "line-height: 0", "line-height: 5px")):
            src = (GRID / NAMES[0 if col else -1]).read_text(encoding="utf8")
            with self.subTest(before=before), self.assertRaises(ValueError):
                layout_atomic_baselines.extract(src.replace(before, after))


if __name__ == "__main__":
    unittest.main()
