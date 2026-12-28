"""Replaced elements need their own draw lists, textures and anonymous text."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class ReplacedInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)

    def panel(self, name, index=0):
        case, = reference.collect(self.folder / name, self.rows[name])
        for key in ("boxes", "expected", "replaced_controls"):
            case[key] = [case[key][index]]
        case["surface"]["replaced"] = [case["surface"]["replaced"][index]]
        return case

    def test_images_use_real_native_content_rect_and_asset(self):
        case = self.panel("flexbox-min-width-auto-002a.html")
        raw = "0 0 0 34 0 0 34 34 | 2 0 0 34 34 B 2 8388736 -1 2 2 30 30 I 1 16 16"
        def run(line):
            return evaluate.compare(case, [("ok", line)])
        result = run(raw)
        self.assertEqual(result["status"], "passed")
        image, = result["replaced_ink"][0]["images"]
        self.assertEqual((image["size"], image["bounds"], image["rgb"]), ([16, 16], [2, 2, 30, 30], 108))
        self.assertEqual(len(image["sha256"]), 64)
        for bad in ("I 2 16 16", "I 1 16 17", "R 108", ""):
            with self.assertRaises(ValueError):
                run(raw.replace("I 1 16 16", bad))
        for bad in ("2.1 2 30 30", "2 2 31 30", "0 0 34 34"):
            with self.assertRaises(ValueError):
                run(raw.replace("2 2 30 30", bad))
        old = protocol.requests(case)
        case["replaced_controls"][0]["items"][1]["resource"]["rgb"] = 255
        self.assertEqual(protocol.requests(case), old)
        failed = run(raw)
        self.assertEqual(failed["status"], "failed")
        self.assertEqual(failed["actual"], result["actual"])

    def test_backdrop_and_inline_svg_do_not_use_the_fixed_control(self):
        for name, raw in (("005", "0 0 784 50 0 0 100 50 | 2 0 0 100 50 R 16711680 0 0 100 50 I 1 40 20"),
                          ("006", "0 0 102 102 1 1 100 100 1 1 100 100 | "
                                  "2 0 0 102 102 B 1 0 -1 1 1 100 100 I 1 20 20")):
            case = self.panel("flexbox-min-width-auto-" + name + ".html")
            subject = dict(case, expected=None, reference=None, replaced_controls=None)
            query, = protocol.requests(case)
            self.assertEqual(protocol.requests(subject), [query])
            self.assertTrue(query.startswith("panel replaced "))
            self.assertEqual(evaluate.compare(case, [("ok", raw)])["status"], "passed")
            changed = deepcopy(case)
            changed["replaced_controls"][0]["fixed"][0][3] -= 1
            self.assertEqual(evaluate.compare(changed, [("ok", raw)])["status"], "failed")
            with self.assertRaises(ValueError):
                evaluate.compare(case, [("ok", raw.replace("| 2", "| 1"))])

    def test_transparent_canvas_still_requires_a_draw_and_independent_text(self):
        case = self.panel("flexbox-basic-canvas-vert-001.xhtml", 1)
        raw = ("0 0 22 200 0 0 22 9 0 188 22 12 | "
               "3 0 0 22 200 R 9498256 0 188 22 12 B 1 32768 -1 1 189 20 10 I 1 300 150")
        label = "| 1 G 612062 3 0 2 1 1 0 0 0 ff 4 7 1 1 0 0 0 00 9 1 1 1 0 0 0 ff"
        text = "| 8 9 7" + label * 2
        def run(line):
            return evaluate.compare(case, [("ok", line)])
        result = run(raw + text)
        self.assertEqual(result["status"], "passed")
        panel, = result["replaced_ink"]
        self.assertIsNone(panel["images"][0]["rgb"])
        self.assertEqual(panel["glyph_runs"], ["a b"])
        moved = run(raw + text.replace("0 2 1 1", "1 2 1 1", 1))
        self.assertEqual((moved["status"], moved["actual"]), ("failed", result["actual"]))
        for bad in (raw, raw.split(" 1 189")[0] + text, raw + text.replace("612062", "612063"),
                    raw + text.replace("8 9 7", "9 9 7")):
            with self.assertRaises(ValueError):
                run(bad)
