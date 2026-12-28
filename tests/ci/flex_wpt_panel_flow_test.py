"""Flow routing must retain individual native paint and text observations."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import panel_flow
from flex_wpt_support.panel_evidence import panel_method


class PanelFlow(unittest.TestCase):
    pair = dict(actual_sha256="1"*64, control_sha256="1"*64, match=True)
    draw = dict(kind="fill", bounds=[0, 0, 40, 15], rgb=0, clip=None)

    def test_single_route(self):
        self.assertIsNone(panel_flow.mode(dict(labels=[])))
        with self.assertRaises(ValueError):
            panel_flow.mode(dict(figure={}, label_flow=[]))
        with self.assertRaises(ValueError):
            panel_flow.requests("not_registered", {}, None)
        for key in ("figure", "document_item", "label_flow", "replaced", "classic", "baselines"):
            self.assertEqual(panel_flow.mode({key: {}}), key)
            self.assertEqual(panel_method(dict(surface={key: {}}), True), "non-pixel")

    def test_figure_needs_the_relevant_paint(self):
        def method(mode, **changes):
            ink = dict(self.pair, **changes)
            return panel_method(dict(comparison="figure-" + mode, figure_ink=ink, labels=[["１２"]]), True)
        self.assertEqual(method("vertical-atomic-rgb", draws=[self.draw]), "native-panel")
        self.assertEqual(method("vertical-atomic-rgb", draws=[{}]), "non-pixel")
        self.assertEqual(method("replaced-border-boxes", draws=[self.draw]), "non-pixel")
        self.assertEqual(method("fullwidth-label-boxes", draws=[self.draw]), "non-pixel")

    def test_observe_every_control(self):
        panel = dict(self.pair, rectangles=[], control_rectangles=[], glyph_runs=["ab"],
                     control_glyph_runs=["ab"], relayout_steps=0)
        case = dict(surface=dict(label_flow=[{}, {}]), label_flow_ink=[panel], label_flow_controls=[{}, {}])
        self.assertEqual(panel_method(case, True), "non-pixel")
        case["label_flow_ink"].append(panel)
        self.assertEqual(panel_method(case, True), "native-panel")
        self.assertEqual(panel_method(dict(case, before=[{}]), True), "non-pixel")

    def test_replaced_evidence_includes_every_image(self):
        draw = dict(self.draw, kind="image")
        panel = dict(self.pair, draws=[draw], images=[draw], glyph_runs=[])
        surface = dict(replaced=[dict(items=[dict(resource={})])])
        def method(**changes):
            return panel_method(dict(surface=surface, replaced_controls=[{}],
                                     replaced_ink=[dict(panel, **changes)]), True)
        self.assertEqual(method(), "native-panel")
        self.assertEqual(method(images=[]), "non-pixel")
        self.assertEqual(method(draws=[self.draw]), "non-pixel")

    def test_document_needs_both_views_and_bounds(self):
        view = dict(sha256="1"*64, width=800, height=600, rectangles=1, glyph_runs=[])
        ink = dict(self.pair, subject=view, control=view, bounds=[[[0, 0, 10, 10]]])
        def method(**changes):
            return panel_method(dict(document_item_ink=dict(ink, **changes), boxes=[{}]), True)
        self.assertEqual(method(), "native-panel")
        self.assertEqual(method(control=dict(view, sha256="2"*64)), "non-pixel")
        self.assertEqual(method(bounds=[]), "non-pixel")
        self.assertEqual(method(subject={}), "non-pixel")

    def test_label_metadata_cannot_be_dropped(self):
        p = dict(self.pair, rectangles=[self.draw], control_rectangles=[self.draw], glyph_runs=["a"])
        case = dict(surface=dict(classic=[[dict(text="a", clip=True)]]), classic_controls=[{}])
        self.assertEqual(panel_method(dict(case, classic_ink=[p]), True), "non-pixel")
        self.assertEqual(panel_method(dict(case, classic_ink=[dict(p, clipped=1)]), True), "native-panel")
        case = dict(surface=dict(baselines=[{}]), baselines_controls=[{}])
        self.assertEqual(panel_method(dict(case, baselines_ink=[p]), True), "non-pixel")
        q = dict(p, control_glyph_runs=["a"])
        self.assertEqual(panel_method(dict(case, baselines_ink=[q]), True), "native-panel")


if __name__ == "__main__":
    unittest.main()
