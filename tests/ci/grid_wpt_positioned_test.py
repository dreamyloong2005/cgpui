"""The pinned dynamic abspos generator is translated, never executed."""
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import geometry, positioned, protocol


class PositionedTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name) / "abspos/positioned-grid-descendants-001.html"
        support = self.path.parent / "support"
        support.mkdir(parents=True)
        digests = {}
        for ext in ("css", "js"):
            helper = support / ("positioned-grid-descendants." + ext)
            helper.write_bytes(b"/* static test stub */")
            digests[ext] = sha256(helper.read_bytes()).hexdigest()
        shell = sha256(b"<script>\nrunTests();\n</script>").hexdigest()
        mocks = patch.multiple(positioned, SUPPORT=digests, SHELL=shell)
        mocks.start()
        self.addCleanup(mocks.stop)

    def translate(self, arguments, extra=""):
        html = f"<script>\nrunTests({{{arguments}}});\n</script>{extra}"
        self.path.write_text(html, encoding="utf-8")
        return positioned.cases(self.path)

    def test_membership(self):
        self.assertTrue(positioned.matches(self.path))
        for prefix in ("", "orthogonal-"):
            for n in range(1, 17):
                self.assertTrue(positioned.matches(
                    self.path.with_name(f"{prefix}positioned-grid-descendants-{n:03d}.html")))
        self.assertFalse(positioned.matches(self.path.with_name("positioned-grid-descendants-017.html")))
        self.assertFalse(positioned.matches(self.path.with_name("positioned-grid-descendants-001-ref.html")))
        self.assertFalse(positioned.matches(Path(self.path.name)))

    def test_line_pairs_and_static_positions(self):
        runs = self.translate('left:"auto", top:"auto", right:"auto", bottom:"auto",')
        self.assertEqual(len(runs), 100)
        self.assertEqual(len({r["children"][0]["children"][0]["declarations"] for r in runs}), 100)
        self.assertEqual(runs[0]["line"], 2)
        self.assertEqual([c["index"] for c in runs[0]["checks"]], [2] * 4 + [4] * 4)
        for run in runs:
            self.assertEqual([c["value"] for c in run["checks"]], [55, 45, 50, 25, 255, 195, 50, 25])
        first, child, second, other = protocol.flatten(runs[0]["children"])
        self.assertEqual(first["child_count"], 1)
        self.assertEqual(first["word_1"], -2)
        self.assertEqual(first["word_2"], 50)
        self.assertEqual(second["declarations"], "grid-area:2 / 2")
        self.assertEqual(child, other)
        self.assertEqual(child["word_0"], 50)
        self.assertTrue(child["absolute"])
        self.assertFalse({"width", "height", "left", "right", "top", "bottom"} & child.keys())
        self.assertEqual(child["declarations"], "grid-column-start:auto;grid-column-end:1;"
                         "grid-row-start:auto;grid-row-end:1")
        self.assertEqual(protocol.request(0, runs[0]), protocol.request(0, {**runs[0], "checks": []}))

    def test_native_comparison_uses_descendants_not_items(self):
        self.translate('left:"auto",top:"auto",right:"auto",bottom:"auto"')
        path = self.path.relative_to(self.path.parents[1]).as_posix()
        cases = geometry.collect(self.path.parents[1], [path], browser=None)[path]
        self.assertEqual(len(cases), 100)
        reply = ("0 0 570 430 5 20 200 150 55 45 50 25 205 170 300 100 255 195 50 25:"
                 + " 0" * 40)
        self.assertEqual(geometry.compare_bounds(cases[0], reply)["status"], "passed")
        bad = geometry.compare_bounds(cases[0], reply.replace("255", "254"))
        self.assertEqual(bad["status"], "failed")
        diff, = bad["differences"]
        self.assertEqual((diff["index"], diff["key"], diff["actual"]), (4, "x", 254))

    def test_orthogonal_trailing_insets_and_stretch(self):
        run = self.translate('left:"auto",right:35,top:"auto",bottom:40,orthogonal:true,')[-1]
        child = run["children"][0]["children"][0]
        self.assertTrue(child["vertical"])
        self.assertIn("writing-mode:vertical-lr", child["declarations"])
        self.assertEqual([c["value"] for c in run["checks"]], [510, 340, 25, 50] * 2)
        stretched = self.translate("left:0,top:30,right:35,bottom:40,")
        self.assertEqual(stretched[0]["children"][0]["children"][0]["left"], 0)
        self.assertEqual([c["value"] for c in stretched[0]["checks"]], [0, 30, 0, 0] * 2)
        self.assertEqual([c["value"] for c in stretched[44]["checks"]], [5, 50, 165, 80] * 2)

    def test_reject_unrecognized_sources_and_dynamic_fields(self):
        valid = "left:0,top:30,right:35,bottom:40,"
        for args in ("left:1,", valid + "right:1", valid + "unknown:3", valid.replace("0", "f()")):
            self.assertEqual(self.translate(args)[0]["kind"], "unsupported")
        self.assertEqual(self.translate(valid, "<style>p{}</style>")[0]["kind"], "unsupported")
        for helper in (self.path.parent / "support").iterdir():
            original = helper.read_bytes()
            helper.write_bytes(b"unexpected")
            self.assertEqual(self.translate(valid)[0]["kind"], "unsupported")
            helper.write_bytes(original)


if __name__ == "__main__":
    unittest.main()
