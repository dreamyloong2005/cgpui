"""Exercise the real SVG inputs and independently computed texture/row checks."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, flows, inventory, protocol, symbol_ink_control


class SymbolInk(unittest.TestCase):
    @unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox sources")
    def test_original_ink_only_and_no_change_to_measured_probes(self):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        for i, n in ((1, 1), (2, 8)):
            name = f"flex-item-aspect-ratio-svg-use-symbol-{i:03}.html"
            case, = flows.collect(folder / name, rows[name])
            original = protocol.requests(case)
            self.assertEqual(len(original), n+1)
            self.assertEqual(original[-1], protocol.request(case["boxes"][-1]))
            self.assertTrue(all(q.startswith(f"panel replaced svg {i-1} ") for q in original[:-1]))
            self.assertEqual(original, protocol.requests(dict(case, expected=[], replaced_controls=[])))
            xml = [bytes.fromhex(q.split()[4]).decode() for q in original[:-1]]
            self.assertIn("<symbol ", xml[-1])
            self.assertIn("<use ", xml[-1])
            if i == 2:
                self.assertNotIn("viewBox", xml[0])
                self.assertIn("<rect ", xml[6])
                self.assertIn("height 20", original[7])
                self.assertIn("height 30", original[7])

    def test_centered_meet_and_opposite_winding_preserve_the_hole(self):
        icon = dict(kind="symbol", viewbox=[0, 0, 4, 4], fill=0x008000,
                    path="M0 0H4V4H0zM1 1V3H3V1z")
        transparent, green = bytes(4), bytes.fromhex("008000ff")
        rows = [green*4, green+transparent*2+green, green+transparent*2+green, green*4]
        self.assertEqual(symbol_ink_control.pixels(icon, 4, 6), transparent*4+b"".join(rows)+transparent*4)
        self.assertEqual(symbol_ink_control.pixels(icon, 6, 4),
                         b"".join(transparent+r+transparent for r in rows))
        solid = dict(icon, path="M0 0H4V4H0zM1 1H3V3H1z")
        self.assertEqual(symbol_ink_control.pixels(solid, 4, 4), green*16)
        with self.assertRaises(ValueError):
            symbol_ink_control.pixels(dict(icon, path="M0 0H2V2z"), 4, 4)

    def test_native_and_control_texture_can_fail_with_matching_geometry(self):
        resource = dict(kind="path", path="M0 0H4V4H0z", fill=0x008000, size=[300, 150], rgb=None)
        blank = dict(fill=None, edge=None)
        panel = dict(items=[blank, dict(blank, resource=resource)], border=0x888888, wrapper=True)
        box = dict(ratio=1, height=4, children=[{}])
        case = dict(kind="flows", comparison="replaced-icon-viewports", boxes=[box, dict(measure_text=True)],
                    expected=[dict(width=4, height=4)], surface=dict(replaced=[panel]),
                    replaced_controls=[deepcopy(panel)])
        raw = "0 4 4 0 0 4 4 0 0 4 4 | 2 0 0 6 6 B 1 8947848 -1 1 1 4 4 I 1 300 150 | 4 4 " + "008000ff"*16
        def test(data, check=case):
            return evaluate.compare(check, [("ok", data), ("ok", "0 0 4 6")])
        good = test(raw)
        self.assertEqual(good["status"], "passed")
        other = deepcopy(case)
        other["replaced_controls"][0]["items"][1]["resource"]["path"] = "M0 0H3V4H0z"
        for bad in (test(raw[:-8]+"ff0000ff"), test(raw, other)):
            self.assertEqual(good["actual"], bad["actual"])
            self.assertEqual(bad["status"], "failed")
            self.assertFalse(bad["replaced_ink"][0]["match"])
        for broken in (raw[:-2], raw.replace("1 1 4 4 I", "2 1 4 4 I"), raw.replace("008000ff", "00000000")):
            with self.assertRaises(ValueError):
                test(broken)
        retained = dict(case, before=[dict(box, height=2), case["boxes"][-1]])
        for before in ("0 2 2", "1 4 4"):
            with self.assertRaises(ValueError):
                test(before + raw[5:], retained)
        self.assertEqual(test("1 2 2" + raw[5:], retained)["status"], "passed")


if __name__ == "__main__":
    unittest.main()
