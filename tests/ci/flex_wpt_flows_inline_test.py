"""Anonymous runs and form controls are measured by CGPUI, not the browser."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, flows, inventory, protocol
from flex_wpt_support.flows_inline import Inline, build
from flex_wpt_support.flows_source import cascade


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class NativeRuns(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)

    def case(self, name):
        with patch.object(flows, "defaults", return_value=("Times New Roman", 16)):
            case, = flows.collect(self.folder / name, self.rows[name])
        self.assertEqual(case["kind"], "flows")
        return case

    def test_anonymous_text_shrinks_relative_to_the_inline_block_control(self):
        case = self.case("flex-inline.html")
        row, run = case["boxes"]
        self.assertEqual(row["style"], "display:inline-flex")
        self.assertEqual(row["margin_top"], -200)
        self.assertNotIn("width", row)
        self.assertTrue(row["children"][0]["text_anonymous"])
        self.assertTrue(run["measure_text"] and run["text_label"])
        self.assertNotIn("text_anonymous", run)
        frames = [[[0, 0, 61, 18], [0, 0, 61, 18]], [[0, 0, 61, 18]]]
        self.assertEqual(flows.compare(case, frames)["status"], "passed")
        frames[0][0][2] = 784
        self.assertEqual(flows.compare(case, frames)["max_difference"], 723)

    def test_vertical_offsets_are_sent_to_native_css_but_do_not_shift_flex_items(self):
        case = self.case("flex-item-vertical-align.html")
        row, *probes = case["boxes"]
        a, text, b = row["children"]
        self.assertTrue(text["text_anonymous"])
        self.assertEqual(a["style"], "vertical-align:10px")
        self.assertEqual(b["style"], "vertical-align:30px")
        self.assertTrue(all(run.get("text_label") and "style" not in run for run in probes))
        self.assertIn("vertical-align:30px".encode().hex(), protocol.requests(case)[0])
        frames = [[[0, 0, 784, 18], [0, 0, 36, 18], [36, 0, 105, 18], [141, 0, 39, 18]],
                  [[0, 0, 36, 18]], [[0, 0, 105, 18]], [[0, 0, 39, 18]]]
        self.assertEqual(flows.compare(case, frames)["status"], "passed")
        frames[0][3][1] = -30
        self.assertEqual(flows.compare(case, frames)["max_difference"], 30)

    def test_radio_and_text_input_follow_the_floated_top_aligned_reference(self):
        case = self.case("flex-vertical-align-effect.html")
        row, field, button = case["boxes"]
        self.assertTrue(field["text_input"] and field["measure_text"])
        self.assertEqual(button, {"radio_em": 16})
        self.assertTrue(all(i["style"] == "vertical-align:middle" for i in row["children"]))
        frames = [[[0, 0, 784, 20], [0, 0, 120, 20], [120, 0, 16, 16]], [[0, 0, 120, 20]], [[0, 0, 16, 16]]]
        self.assertEqual(flows.compare(case, frames)["status"], "passed")
        frames[0][2][1] = 2
        self.assertEqual(flows.compare(case, frames)["max_difference"], 2)

    def test_inline_scripts_cannot_be_silently_ignored(self):
        name = "flex-inline.html"
        row = self.rows[name]
        test = Inline(self.folder / name, row["urls"][0])
        ref = row["references"][0][0]
        control = Inline(test.base / ref.lstrip("/"), ref)
        cascade(test, 16)
        cascade(control, 16)
        test.scripts.append("document.body.offsetTop;")
        with self.assertRaises(ValueError):
            build(test, control, "Times New Roman", 16)


if __name__ == "__main__":
    unittest.main()
