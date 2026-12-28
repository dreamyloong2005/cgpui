"""Require independent track, margin, baseline and paint agreement on both sides."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import corpus, margin_baseline_proof as proof, pixels

GRID = corpus.CACHE / "upstream" / corpus.GRID
NAME = "alignment/grid-item-content-baseline-001.html"
REF = NAME.replace(".html", "-ref.html")
CSS = "span {background: lime;}\n"
SOURCE = '<div class="grid c hl"><span class="lb vr pbe">A<br>B</span><span class="lb vr">M<br>N</span></div>'
TARGET = ('<div class="grid c hl"><span style="padding-block-end:7px;" class="lb vr pbe">A<br>B</span>'
          '<span style="padding-block-end:5px;" class="lb vr">M<br>N</span></div>')
FIXED = ".grid { grid: 100px / repeat(4, auto); }\n"
SIDE = ('<div class="grid vl"><span class="fb vr pbs">A<br>B</span>'
        '<span class="fb vr">M<br>N</span><span class="fb s vr">X<br>Z</span></div>')
SIDE_REF = ('<div class="grid vl"><span style="padding-block-start:15px;" class="fb vr pbs">A<br>B</span>'
            '<span style="padding-block-start:7px;" class="fb vr">M<br>N</span>'
            '<span style="padding-block-start:23px; padding-block-end:55px;" class="fb s vr">X<br>Z</span></div>')


def commands(track, reference, margin=True):
    # Independently tabulate the outer edges and first Ahem glyph positions.
    if reference or not margin:
        # Third item's border starts at x=3 until the 105px group fits.
        x = max(0, track-105)
        boxes = [(46+x, 57, 67+x), (34+x, 69, 65+x), (3+x, 100, 69+x)]
    else:
        x = track-100
        boxes = [(41+x, 57, 62+x), (29+x, 74, 60+x), (3, track, 64+x)]
    paint = []

    def frame(x, y, w, h, t):
        for rect in ([x, y, w, t], [x+w-t, y+t, t, h-t*2],
                     [x, y+h-t, w, t], [x, y+t, t, h-t*2]):
            paint.append([*rect, 0, 0, 0])

    frame(0, 0, track+6, 72, 2)
    for (x, w, first), (y, em) in zip(boxes, [(3, 20), (25, 30), (57, 10)], strict=True):
        paint.append([x, y, w, em+2, 0, 255, 0])
        frame(x, y, w, em+2, 1)
        for left in (first, first-em):
            paint.append([left, y+1, em, em, 0, 0, 0])
    return paint


def responses():
    return [("ok", " ".join(str(v) for rect in commands(track or 100, ref, track is not None) for v in rect))
            for ref in (False, True) for track in (100, 104, 105, 106, None)]


def sample():
    row = proof._request(SOURCE, (CSS + SOURCE).encode(), False)
    target = proof._request(TARGET, (CSS + TARGET).encode(), True)
    a, _ = proof._model(row, False)
    b, _ = proof._model(target, True)
    row.update(file=NAME, reference=REF, line=2, id=12345, baseline_index=0, actual=a,
               reference_case=target | dict(line=2), expected_rectangles=b, **pixels.compare(a, b))
    return row


class MarginBaselineProof(unittest.TestCase):
    def test_last_margin_and_nonzero_shim(self):
        row = sample()
        # Margin-left 3 + border 1 + padding-left 7 + descent 4 = 15.
        # Other child: 1 + 6 = 7, so its content needs 8px inside its border.
        self.assertEqual(row["actual"][11], [3, 25, 70, 32, 0, 255, 0])
        self.assertEqual(row["expected_rectangles"][11], [6, 25, 67, 32, 0, 255, 0])
        self.assertEqual(row["actual"][-1], [12, 26, 30, 30, 0, 0, 0])
        self.assertEqual(row["actual"][-2:], row["expected_rectangles"][-2:])
        self.assertEqual(row["differing_pixels"], 126)

    def test_only_fully_reproduced_mismatches(self):
        row = sample()
        original = deepcopy(row)
        pin = sha256((CSS + SOURCE + "\0" + CSS + TARGET).encode()).hexdigest()
        with tempfile.TemporaryDirectory() as directory, patch.dict(proof.PIN, {NAME: pin}):
            root = Path(directory)
            (root / "alignment").mkdir()
            (root / NAME).write_bytes((CSS + SOURCE).encode())
            (root / REF).write_bytes((CSS + TARGET).encode())
            evidence = proof.verify(root, [row])[row["id"]]
            self.assertEqual(evidence["subject"]["margin_insets"], [0, 0])
            self.assertEqual(evidence["reference"]["margin_insets"], [0, 3])
            self.assertEqual(evidence["subject"]["baseline_distance"], 15)
            self.assertEqual(row, original)
            for change in (dict(error="err"), dict(status="unsupported"), dict(line=0),
                           dict(differing_pixels=1), dict(first_difference=None), dict(reference="bad"),
                           dict(baseline_index=1), dict(declarations="display:block")):
                self.assertFalse(proof.verify(root, [row | change]))
            for field in ("actual", "expected_rectangles"):
                bad = deepcopy(row)
                bad[field][-1][-1] += 1
                bad.update(pixels.compare(bad["actual"], bad["expected_rectangles"]))
                self.assertFalse(proof.verify(root, [bad]))
            for side in (None, "reference_case"):
                bad = deepcopy(row)
                (bad[side] if side else bad)["children"][0]["margin_left"] = 0
                self.assertFalse(proof.verify(root, [bad]))
            (root / REF).write_bytes((CSS + TARGET.replace("5px", "8px")).encode())
            self.assertFalse(proof.verify(root, [row]))

    @unittest.skipUnless((GRID / NAME).exists(), "requires cached WPT")
    def test_pinned_reverse_groups_and_null_controls(self):
        rows = []
        for name in proof.PIN:
            ref = name.replace(".html", "-ref.html")
            def panels(path):
                return [(i, s) for i, s in enumerate((GRID / path).read_text().splitlines(), 1)
                        if s.startswith('<div class="grid')]
            for i, ((line, source), (link, target)) in enumerate(zip(panels(name), panels(ref), strict=True)):
                if i < 24:
                    continue
                row = proof._request(source, (GRID / name).read_bytes(), False)
                other = proof._request(target, (GRID / ref).read_bytes(), True)
                a, _ = proof._model(row, False)
                b, _ = proof._model(other, True)
                row.update(file=name, line=line, reference=ref, id=len(rows), baseline_index=i,
                           reference_case=other | dict(line=link), actual=a,
                           expected_rectangles=b, **pixels.compare(a, b))
                self.assertEqual(row["status"], "failed" if i % 2 else "passed")
                rows.append(row)
        with patch.object(proof.protocol, "run", return_value=responses()) as run:
            evidence = proof.verify(GRID, rows)
        self.assertEqual(len(evidence), 24)
        self.assertEqual(sum(bool(e["reference"]["safe_overflow"]) for e in evidence.values()), 1)
        run.assert_called_once()


class SafeBaselineGroup(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        (self.root / "alignment").mkdir()
        source, ref = [(CSS + FIXED + line).encode() for line in (SIDE, SIDE_REF)]
        (self.root / NAME).write_bytes(source)
        (self.root / REF).write_bytes(ref)
        pin = patch.dict(proof.PIN, {NAME: sha256(source + b"\0" + ref).hexdigest()})
        pin.start()
        self.addCleanup(pin.stop)
        runner = patch.object(proof.protocol, "run", return_value=responses())
        self.native = runner.start()
        self.addCleanup(runner.stop)
        self.a, self.b = proof._request(SIDE, source, False), proof._request(SIDE_REF, ref, True)
        a, b = commands(100, False), commands(100, True)
        self.row = dict(self.a, file=NAME, line=3, id=99, reference=REF, baseline_index=0,
                        reference_case=dict(self.b, line=3), actual=a, expected_rectangles=b, **pixels.compare(a, b))

    def test_safe_group_moves_all_three_while_preserving_their_baselines(self):
        original = deepcopy(self.row)
        evidence = proof.verify(self.root, [self.row])[99]
        self.assertEqual(original, self.row)
        self.assertEqual(self.row["differing_pixels"], 750)
        self.assertEqual(evidence["subject"]["shims"], [0, 12, 28])
        self.assertEqual(evidence["subject"]["baseline_distance"], 37)
        ref = evidence["reference"]
        self.assertEqual((ref["intrinsic"], ref["track"], ref["safe_overflow"]), (105, 100, 5))
        self.assertEqual(ref["shims"], [0, 5, 5])
        self.assertEqual(ref["margin_insets"], [-5, 0, 0])
        self.assertEqual(ref["baseline_distance"], 32)
        self.assertEqual(ref["native_controls"]["tracks"], [100, 104, 105, 106])
        self.assertEqual(ref["native_controls"]["matching_without_margin"], 100)
        expected = []
        for query in (self.a, self.b):
            for track in (100, 104, 105, 106):
                css = query["declarations"].replace("100px", f"{track}px")
                expected.append(dict(query, declarations=css))
            zero = deepcopy(query)
            del zero["children"][0]["margin_right"]
            expected.append(zero)
        self.native.assert_called_once_with(expected)

    def test_unsafely_end_aligned_or_partially_repositioned_group_stays_unexplained(self):
        for indexes in (range(4, 25), range(4, 18), range(18, 25), [23]):
            old = deepcopy(self.row)
            for i in indexes:
                old["expected_rectangles"][i][0] -= 5
            old.update(pixels.compare(old["actual"], old["expected_rectangles"]))
            self.assertEqual(old["status"], "failed")
            self.assertFalse(proof.verify(self.root, [old]))
        for change in ({"native_error": "failure"}, {"id": False}, {"baseline_index": False}):
            self.assertFalse(proof.verify(self.root, [self.row | change]))
        self.native.assert_not_called()

    def test_native_boundary_probes_require_all_commands_and_both_sides(self):
        for i, (_, raw) in enumerate(responses()):
            for bad in (("error", raw), ("ok", raw[:-1]+"1"), ("ok", raw+" 0")):
                answers = responses()
                answers[i] = bad
                self.native.return_value = answers
                self.assertFalse(proof.verify(self.root, [self.row]))
        self.native.return_value = responses()[:-1]
        self.assertFalse(proof.verify(self.root, [self.row]))
