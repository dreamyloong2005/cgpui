"""§12.5.1 witnesses must explain the whole failed assertion, not just track sizes."""
from copy import deepcopy
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import evaluate, spanning_distribution as distribution, spanning_proof as proof


def text_item(css, widths):
    return dict(declarations=css, min_content=max(widths),
                max_content=sum(widths) + 10 * (len(widths)-1), space_width=10, line_height=10,
                vertical=False, vertical_rl=False, sideways=False,
                **{f"word_{i}": width for i, width in enumerate(widths)})


def panel():
    child = text_item("grid-column-start:1;grid-column-end:-1;grid-row-start:2", [30, 20, 30])
    child.update(padding_top=2, fill_r=250, fill_g=128, fill_b=114, glyph_r=0, glyph_g=0, glyph_b=0)
    markers = [dict(absolute=True, declarations=f"grid-column-start:{i}", height=5, left=0, right=0, top=0,
                    fill_r=r, fill_g=g, fill_b=b)
               for i, (r, g, b) in enumerate([(255, 165, 0), (128, 0, 128)], 1)]
    name = proof.COLUMNS
    css = "display:grid;grid-template-columns:{};column-gap:5px;justify-content:start"
    case = dict(file=name, line=1, id=765, kind="reftest", property="grid-panel", expected=[],
                context=dict(width=100, padding_top=10, fill_r=128, fill_g=128, fill_b=128),
                children=[child, *markers],
                declarations=css.format("min-content fit-content(40px)"), compare_baseline=False,
                reference=name.replace(".html", "-ref.html"))
    ref = dict(case, declarations=css.format("12.5px 40px"))
    case.update(reference_case=ref)
    # Geometry alone would hide a paint difference, so the probe also requires
    # byte-identical unabridged painting at the independently computed size.
    native = ("ok", "100 22 20 : 0 0 100 22 128 128 128 0 10 100 12 250 128 114 "
              "0 12 30 10 0 0 0 40 12 20 10 0 0 0 70 12 30 10 0 0 0 0 0 100 5 255 165 0 60 0 40 5 128 0 128")
    legacy = ("ok", "100 42 20 : 0 0 100 42 128 128 128 0 10 57.5 32 250 128 114 "
              "0 12 30 10 0 0 0 0 22 20 10 0 0 0 0 32 30 10 0 0 0 0 0 100 5 255 165 0 17.5 0 82.5 5 128 0 128")
    case.update(evaluate.compare(case, native, [legacy]))
    return case, [("ok", "55px 40px"), native, native, legacy]


def geometry():
    case = dict(file=proof.MINMAX, id=99, line=1, kind="geometry", expected=[], property="",
                declarations="display:grid;grid-template-columns:minmax(min-content, 50px) "
                             "minmax(max-content, 140px);grid-template-rows:50px 100px",
                context=dict(width=1000), checks=[])
    span = text_item("grid-column-start:1;grid-column-end:-1;grid-row-start:1", [50]*3)
    items = [span, *(dict(declarations=f"grid-column-start:{i};grid-row-start:1") for i in (1, 2))]
    case["children"] = [dict(child, width_percent=100, height_percent=100) for child in items]
    for i, width in enumerate([195, 50, 145], 1):
        for key, value in (("width", width), ("height", 50)):
            case["checks"].append(dict(index=i, key=key, value=value, authored=str(value), line=1+i,
                                       attribute=f"data-expected-{key}", mode="offset", adjust=0))
    def raw(w):
        return "ok", f"0 0 1000 150 0 0 {50+w} 50 0 0 50 50 50 0 {w} 50 :" + " 0"*32
    case.update(evaluate.compare(case, raw(140), []))
    case.update(check_layout=["failed" if i in (0, 4) else "passed" for i in range(6)],
                wpt_messages=[[i, "wrong width"] for i in (0, 4)])
    return case, [("ok", "50px 140px"), raw(140), raw(140), raw(145)]


class SpanningProofTest(unittest.TestCase):
    def verify(self, case, stream):
        before = deepcopy(case)
        with patch.object(proof, "_reviewed", return_value=True), \
                patch.object(proof.protocol, "run", return_value=stream):
            result = proof.verify(Path(), [case])
        self.assertEqual(case, before)
        return result.get(case["id"])

    def test_two_axis_calculations_and_legacy_controls(self):
        for template, single, expected, legacy in (
            ("fit-content(40px) max-content", 50, (40, 55), (0, 95)),
            ("min-content fit-content(40px)", 0, (55, 40), (12.5, 40)),
            ("min-content fit-content(40px)", 50, (45, 50), (0, 50)),
            ("min-content max-content fit-content(30px)", 60, (15, 60, 15), (0, 90, 0)),
        ):
            self.assertEqual(distribution.fit(template, single, 30, 100, 5), (expected, legacy))

    def test_missing_or_changed_html_is_not_eligible(self):
        case, _ = panel()
        with tempfile.TemporaryDirectory() as tmp, patch.object(proof.protocol, "run") as run:
            file = Path(tmp) / case["file"]
            file.parent.mkdir()
            file.write_text("changed")
            self.assertEqual(proof.verify(Path(tmp), [case]), {})
            run.assert_not_called()

    def test_probe_requires_reproducibility_and_exact_tracks_and_paint(self):
        case, answers = panel()
        self.assertEqual(self.verify(case, answers)["resolved"], "55px 40px")
        for i, bad in enumerate(["54.999px 40px", "100 21 20 : 0 0 55 5 255 165 0",
                                 "100 22 20 : 0 0 55 5 255 165 1", "100 40 20 : 0 0 12.5 5 255 165 0"]):
            altered = answers.copy()
            altered[i] = ("ok", bad)
            self.assertIsNone(self.verify(case, altered))
            altered[i] = ("error", "probe failed")
            self.assertIsNone(self.verify(case, altered))
        for change in (dict(error="native error"), dict(children=[]), dict(frame=[100, 21, 20]),
                       dict(context=dict(width=99, padding_top=10)), dict(status="unsupported"),
                       dict(reference_case=dict(case["reference_case"], context={"width": 150}))):
            self.assertIsNone(self.verify(case | change, answers))

    def test_checklayout_requires_all_original_widths_heights_and_trace(self):
        case, answers = geometry()
        self.assertEqual(self.verify(case, answers)["resolved"], "50px 140px")
        for change in (dict(actual=case["actual"][:-1]), dict(check_layout=["failed"]*6),
                       dict(replay_disagreement=[1]), dict(checks=case["checks"][:-1]),
                       dict(differences=case["differences"][:-1]), dict(wpt_messages=[])):
            self.assertIsNone(self.verify(case | change, answers))
        answers[1] = answers[2] = ("ok", answers[1][1].replace("140 50", "140 49"))
        case.update(evaluate.compare(case, answers[1], []))
        case["check_layout"][-1] = "failed"
        case["wpt_messages"].append([5, "also wrong height"])
        self.assertIsNone(self.verify(case, answers))

    def test_matching_control_alone_does_not_excuse_a_shared_paint_bug(self):
        case, answers = panel()
        for idx in (1, 3):
            wrong = answers.copy()
            wrong[idx] = ("ok", wrong[idx][1].replace("0 12 30", "1 12 30"))
            wrong[2] = wrong[1]
            self.assertIsNone(self.verify(case, wrong))


if __name__ == "__main__":
    unittest.main()
