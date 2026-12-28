"""Labelled flows need both exact geometry and independent foreground coverage."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, flows, inventory, label_flow_ink_source, protocol


class PanelTests(unittest.TestCase):
    def setUp(self):
        child = dict(style={"display": "inline-block", "width": "10px", "height": "10px",
                            "line-height": "10px", "text-align": "center", "background": "green"}, text="A")
        host = dict(style={}, children=[child])
        surface = label_flow_ink_source.describe(host)
        strip = dict(available=10, style={}, items=[dict(index=0, style=child["style"])])
        self.case = dict(kind="flows", comparison="labelled-flow-border-boxes", boxes=[dict(children=[{}])],
                         expected=[dict(strips=[strip], identities=[["A"]], back=None)],
                         surface=dict(label_flow=[surface]), label_flow_controls=[[deepcopy(surface)]])
        self.atlas = "1 4 6 atlas 1 0 4" + " G 41 1 0 0 1 1 0 0 0 ff"*4
        self.panel = "0 0 0 10 10 0 0 10 10 | 2 R 0 0 10 10 0 128 0 G 41 1 3 6 1 1 0 0 0 ff"

    def result(self, panel):
        return evaluate.compare(self.case, [("ok", panel), ("ok", self.atlas)])

    def test_geometry_and_coverage_are_both_required(self):
        self.assertEqual(self.result(self.panel)["status"], "passed")
        moved = self.result(self.panel.replace("10 10 0 0", "10 10 0.01 0"))
        self.assertTrue(moved["label_flow_ink"][0]["match"])
        self.assertEqual(moved["status"], "failed")
        for old, new in (("3 6", "4 6"), ("128", "129"), ("ff", "fe")):
            result = self.result(self.panel.replace(old, new))
            self.assertEqual(result["max_difference"], 0)
            self.assertEqual(result["status"], "failed")
            self.assertFalse(result["label_flow_ink"][0]["match"])
        self.case["label_flow_controls"][0][0]["items"][0]["center"] = False
        self.assertEqual(self.result(self.panel)["status"], "failed")

    def test_incomplete_runs_and_mutations_fail_closed(self):
        for panel in (self.panel.replace("G 41", "G 42"), self.panel[:-1], "1" + self.panel[1:]):
            with self.assertRaises(ValueError):
                self.result(panel)
        with self.assertRaises(ValueError):
            evaluate.compare(self.case, [("ok", self.panel)])
        with self.assertRaises(ValueError):
            evaluate.compare(self.case, [("ok", self.panel), ("ok", self.atlas), ("ok", self.atlas)])

    def test_ahem_hyphen_is_a_square_but_not_every_character_is(self):
        s = {"font-family": "Ahem", "line-height": "16px", "font-size": "16px"}
        def label(word):
            return label_flow_ink_source.describe(dict(style={}, children=[dict(style=s, text=word)]))
        self.assertEqual(label("1-2")["items"][0]["ahem"], 16)
        with self.assertRaises(ValueError):
            label("1-p")


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class PinnedPanels(unittest.TestCase):
    def test_only_subjects_enter_native_transport(self):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        with patch.object(flows, "defaults", return_value=("Times New Roman", 16)):
            cases = [flows.collect(folder / path, row)[0] for path, row in inventory.inventory(folder, names).items()
                     if flows.scope.LABELLED.fullmatch(path)]
        self.assertEqual(len(cases), 18)
        self.assertEqual(sum(len(c["label_flow_controls"]) for c in cases), 25)
        for c in cases:
            inputs = protocol.requests(c)
            n = len(c["surface"]["label_flow"])
            steps = 1 + len(c["during"]) if "before" in c else 0
            self.assertTrue(all(line.startswith(f"panel label_flow {steps} ") for line in inputs[:n]))
            self.assertEqual(len(c["label_flow_controls"]), n)
            edited = deepcopy(c)
            edited.update(expected=[], label_flow_controls=[], reference="unrelated")
            self.assertEqual(protocol.requests(edited), inputs)
            item = edited["surface"]["label_flow"][0]["items"][0]
            item["fill"] = 1234
            self.assertNotEqual(protocol.requests(edited), inputs)


if __name__ == "__main__":
    unittest.main()
