"""Probe new positioning controls independently of the production solver."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, position, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class PositionContent(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)

    def subject(self, stem):
        name = "abspos/" + stem + ".html"
        return position.collect(self.folder / name, self.rows[name])[0]

    def test_external_padding_box_and_independent_reference(self):
        case = self.subject("flex-abspos-align-self-safe-outer-cb-002.tentative")
        block = case["boxes"][1]
        self.assertTrue(block["relative_container"])
        panel, = block["children"]
        self.assertEqual(panel["margin_left"], 125)
        self.assertNotIn("left", panel["children"][0])
        self.assertEqual(case["expected"][1][2][0], 3 + 106 + 5)
        changed = deepcopy(case["expected"])
        changed[1][2][0] -= 1
        self.assertEqual(position.compare(case, changed)["status"], "failed")
        self.assertEqual(position.compare(case, case["expected"])["status"], "passed")

    def test_full_justify_self_matrix_reaches_native_parser(self):
        case = self.subject("flex-abspos-staticpos-justify-self-001")
        styles = [box["children"][0]["style"] for box in case["boxes"]]
        self.assertEqual(len(styles), 28)
        self.assertEqual(len(set(styles)), 14)
        self.assertIn("justify-self:last baseline", styles)

    def test_abspos_does_not_participate_in_space_distribution(self):
        case = self.subject("flexbox_absolute-atomic")
        strip = [[0, 0, 800, 60], [180, 20, 40, 20], [380, -980, 40, 20], [580, 20, 40, 20]]
        control = deepcopy(strip[:2] + strip[-1:])
        self.assertEqual(position.compare(case, [strip, control])["status"], "passed")
        strip[-1][0] -= 1
        self.assertEqual(position.compare(case, [strip, control])["status"], "failed")

    def test_visible_text_alone_breaks_blank_reference(self):
        case = self.subject("flexbox_inline-abspos")
        data = [[[0, 0, 784, 0], [0, -320, 50, 24], [0, -31, 50, 24]]]
        self.assertEqual(position.compare(case, data)["status"], "failed")
        data[0][-1][1] -= 1
        self.assertEqual(position.compare(case, data)["status"], "passed")

    def test_legacy_alignment_keeps_safe_declaration_and_translates_paint(self):
        name = "flexbox-safe-overflow-position-006.html"
        case, = position.collect(self.folder / name, self.rows[name])
        self.assertIn("-webkit-box-align:end", case["boxes"][0]["style"])
        self.assertIn("align-self:safe center", case["boxes"][0]["children"][0]["style"])
        data = [[[0, 0, 90, 90], [0, -10, 100, 100]]]
        self.assertEqual(position.compare(case, data)["status"], "passed")
        data[0][1][1] += 1
        self.assertEqual(position.compare(case, data)["differing_pixels"], 200)

    def test_legacy_vertical_text_needs_a_vertical_native_run(self):
        name = "webkit-box-vertical-writing-mode.html"
        case, = position.collect(self.folder / name, self.rows[name])
        label = [[0, 0, 18, 166], [0, 0, 18, 166]]
        self.assertEqual(position.compare(case, [label, label])["status"], "passed")
        label[1][2:] = [166, 18]
        self.assertEqual(position.compare(case, [label, label])["status"], "failed")

    def test_dynamic_line_breaks_reflow_and_abspos_overflow(self):
        case = self.subject("position-absolute-005")
        self.assertTrue(protocol.requests(case)[0].startswith("position history "))
        info = case["indices"]
        frames = [[0, 0, 400, 100] for _ in range(info["index"])]
        frames[info["history"]][3] = 8 * 19.2
        self.assertEqual(position.compare(case, [frames])["status"], "passed")
        frames[info["abs"]][2] += 1
        self.assertEqual(position.compare(case, [frames])["status"], "failed")


if __name__ == "__main__":
    unittest.main()
