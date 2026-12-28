"""Do not infer a full observation from a flattened or incomplete surface."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support.panel_evidence import panel_method


class PanelEvidence(unittest.TestCase):
    pair = dict(actual_sha256="0"*64, control_sha256="0"*64, match=True)

    def test_independent_text_and_box_layers(self):
        layers = dict(self.pair, boxes=self.pair, ahem=self.pair)
        def method(**changes):
            return panel_method(dict(writing_controls=[{}], writing_ink=[dict(layers, **changes)]), True)
        self.assertEqual(method(), "native-panel")
        self.assertEqual(method(ahem=None), "non-pixel")
        self.assertEqual(method(boxes=dict(self.pair, match=False)), "non-pixel")
        self.assertEqual(method(ahem=dict(self.pair, actual_sha256="1"*64)), "non-pixel")

    def test_relayout_subject_and_control_are_bound(self):
        pair = dict(self.pair, subject=dict(sha256="0"*64), control=dict(sha256="0"*64), relayout_steps=2)
        case = dict(surface=dict(paired=True), before=[{}], during=[[{}]])
        self.assertEqual(panel_method(case, True), "non-pixel")
        self.assertEqual(panel_method(dict(case, pair_ink=pair), True), "native-panel")
        self.assertEqual(panel_method(dict(before=[{}], during=[[{}]], table_ink=pair), True), "native-panel")
        self.assertEqual(panel_method(dict(surface=dict(table=True)), True), "non-pixel")
        for change in (dict(control={}), dict(subject=None), dict(relayout_steps=1),
                       dict(subject=dict(sha256="1"*64))):
            self.assertEqual(panel_method(dict(case, pair_ink=dict(pair, **change)), True), "non-pixel")


if __name__ == "__main__":
    unittest.main()
