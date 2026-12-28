"""Geometry-preserving native paint for inline labels, baseline groups and reference tables."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, flows, flow_multiline, inventory, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox source")
class LineRuns(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        font = ("Times New Roman", 16)
        cls.cases = {}
        with patch.object(flows, "defaults", return_value=font), patch.object(flow_multiline, "defaults", return_value=font):
            for name, row in rows.items():
                if not (name == "multiline-reverse-wrap-baseline.html" or
                        flows.scope.INLINE.fullmatch(name) or flows.scope.BASELINE.fullmatch(name)):
                    continue
                case, = flows.collect(folder / name, row, object())
                cls.cases[name] = case

    def test_atlas_queries_do_not_contain_the_control_positions(self):
        self.assertEqual(len(self.cases), 7)
        for case in self.cases.values():
            queries = protocol.requests(case)
            self.assertTrue(all(q.startswith("panel line_runs ") for q in queries))
            self.assertEqual(len(queries), len(case["boxes"]))
            self.assertEqual(queries, protocol.requests(dict(case, line_runs_controls=[], expected=None)))

    def test_standalone_strut_has_no_visible_glyph_probe(self):
        case = self.cases["multiline-reverse-wrap-baseline.html"]
        lines = protocol.requests(case)
        self.assertEqual(len(lines), 15)
        self.assertTrue(lines[13].startswith("panel line_runs 0 "))
        self.assertTrue(lines[5].startswith("panel line_runs 3 "))

    def test_radio_theme_stays_out_of_intrinsic_measurement(self):
        case = self.cases["flex-vertical-align-effect.html"]
        live, _, radio = protocol.requests(case)
        for query in (live, radio):
            self.assertIn("radio_em", query)
            self.assertNotIn("form_skin", query)
            self.assertNotIn("border_", query)

    def test_multiline_control_requires_all_hard_breaks(self):
        from flex_wpt_support import line_runs_ink_source
        case = deepcopy(self.cases["multiline-reverse-wrap-baseline.html"])
        del case["boxes"][5]["text_break_1"]
        with self.assertRaisesRegex(ValueError, "forced break"):
            line_runs_ink_source.requests(case, protocol.request)

    def test_brush_perturbation_only_changes_one_source_request(self):
        for case in self.cases.values():
            changed = deepcopy(case)
            paint = changed["surface"]["line_runs"][0]
            next(item for item in paint["items"] if item["fill"] is not None)["fill"] = 0x123456
            self.assertEqual(changed["boxes"], case["boxes"])
            a, b = protocol.requests(case), protocol.requests(changed)
            self.assertNotEqual(a[0], b[0])
            self.assertEqual(a[1:], b[1:])


if __name__ == "__main__":
    unittest.main()
