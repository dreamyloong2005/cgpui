"""Independent placement and coloring of centered, right-aligned and Ahem words."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, row_format_control, row_formats


class FormattedRows(unittest.TestCase):
    def test_color_position_and_metrics_of_independent_glyphs(self):
        word = dict(text="X", ink=0xffffff, align="center")
        atlas = "4 6 atlas 1 0 0" + " G 58 1 0 0 1 1 0 0 0 ff"*4
        def draw(input_word, data):
            return row_format_control.label(input_word, [1, 3, 12, 10], iter([data]))
        self.assertEqual(draw(word, atlas), "G 58 1 5 5 1 1 255 255 255 ff")
        self.assertEqual(draw(dict(word, align="right", ink=0), atlas), "G 58 1 9 3 1 1 0 0 0 ff")
        for bad in ("nan " + atlas[2:], atlas.replace("58", "59")):
            with self.assertRaises(ValueError):
                draw(word, bad)

    def test_supported_ahem_outline_only(self):
        item = dict(text="aaa", style={"font-family": "ahem"})
        host = dict(style={}, children=[item])
        word, = row_formats.describe(host, 4)["items"]
        self.assertEqual(row_format_control.label(word, [0, 0, 12, 4], iter(())), "R 0 0 12 4 0 0 0")
        with self.assertRaises(ValueError):
            row_format_control.label(word, [0, 0, 8, 4], iter(()))
        item["text"] = "p"
        with self.assertRaises(ValueError):
            row_formats.describe(host, 4)

    @unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
    def test_fixed_anchor_requests_preserve_original_order_and_exclude_reference(self):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        scenarios = {"flexbox_flex-natural-mixed-basis-auto.html": 0, "flexbox_order.html": 4,
                     "flexbox_rtl-order.html": 4}
        for side in ("start", "end"):
            for suffix in ("", "-rtl"):
                scenarios[f"flexbox_justifycontent-{side}{suffix}.html"] = 3
        with patch("flex_wpt_support.reference_labels.defaults", return_value=("Example", 16)), \
             patch("flex_wpt_support.reference_rows.defaults", return_value=("Example", 16)):
            for name, probes in scenarios.items():
                case, = reference.collect(folder / name, rows[name], object())
                inputs = protocol.requests(case)
                self.assertEqual(len(inputs), 1+probes)
                self.assertTrue(inputs[0].startswith("panel formatted "))
                self.assertEqual(inputs, protocol.requests(dict(case, expected=[], row_controls=[])))
                self.assertTrue(all("width" not in v and v.endswith(" metrics") for v in inputs[1:]))
                changed = deepcopy(case)
                changed["surface"]["labels"][0]["items"][0]["ink"] = 0x123456
                self.assertNotEqual(inputs[0], protocol.requests(changed)[0])
                self.assertEqual(case["row_controls"], changed["row_controls"])


if __name__ == "__main__":
    unittest.main()
