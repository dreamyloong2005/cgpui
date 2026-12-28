"""Check probe generation with a synthetic, digest-bound input."""
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import sizing_probes as probes


class SizingProbesTest(unittest.TestCase):
    def test_indefinite_fit_content_keeps_box_and_item_separate(self):
        data = b"""<style>.container{width:150px}
          .item::before, .item::after {float:left;width:40px;height:40px}</style>
        <script>const minContent = 40; const maxContent = 80;
          for (const percentage of [0, 75, 100]) {assert_equals(a, b)}</script>"""
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "test.html"
            path.write_bytes(data)
            with patch.dict(probes.DIGESTS, {probes.FIT: sha256(data).hexdigest()}):
                rows = probes.cases(path, probes.FIT)
                path.write_bytes(data + b" ")
                with self.assertRaisesRegex(ValueError, "unreviewed"):
                    probes.cases(path, probes.FIT)
        self.assertEqual(len(rows), 24)
        self.assertEqual([c["value"] for c in rows[0]["checks"]], [0, 80, 80, 80])
        self.assertEqual(rows[0]["children"][0]["min_width"], 0)
        self.assertEqual(rows[3]["expected"], ["60px"])
        self.assertIn("fit-content(calc(0px + 75%))", rows[9]["declarations"])
        self.assertNotIn("min_width", rows[12]["children"][0])
        self.assertEqual(rows[13]["expected"], ["40px"])
        self.assertEqual([c["value"] for c in rows[-2]["checks"]], [80, 40, 80, 40])
        self.assertEqual(rows[-1]["context"]["available_width"], 150)


if __name__ == "__main__":
    unittest.main()
