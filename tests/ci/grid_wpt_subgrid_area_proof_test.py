"""Verify the Grid §10.1 proof without WPT, fonts, browser or an adapter build."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import counter_frames, protocol, subgrid_area_proof as proof


def paint(reference):
    probes = [(93, 60), (93, 144), (93, 177), (36, 57), (36, 10),
              (153, 60), (46, 167), (36, 177), (213, 57), (237, 33)]
    if reference:
        probes[1], probes[2], probes[7] = (93, 147), (93, 180), (33, 180)
    cmds = []

    def word(s, x, y):
        cmds.append(f"G {s.encode().hex()} {len(s)}" + "".join(
            f" {x+j} {y} 1 1 0 0 0 ff" for j in range(len(s))))

    for i, (x, w) in enumerate(probes):
        y = 39*i
        cmds.extend([f"0 {y} 506 1 0 0 0", f"505 {y+1} 1 37 0 0 0",
                     f"0 {y+38} 506 1 0 0 0", f"0 {y+1} 1 37 0 0 0"])
        for n in range(10):
            cmds.append(f"{3+30*n} {y+2} 30 12 255 192 203")
            word(str(n+1), 4+30*n, y+5)
        cmds.extend([f"33 {y+14} 240 23 255 255 0", f"33 {y+14} 240 3 0 0 0",
                     f"270 {y+17} 3 17 0 0 0", f"33 {y+34} 240 3 0 0 0",
                     f"33 {y+17} 3 17 0 0 0", f"{x} {y+17} {w} 17 192 192 192"])
        word("x", x if i < 5 else x+w-1, y+21)
    return "506 39 "*10 + "::" + " ".join(cmds)


class SubgridAreaProof(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.grid = Path(tmp.name)
        (self.grid/"subgrid").mkdir()
        (self.grid/proof.TEST).write_bytes(b"test")
        (self.grid/proof.REF).write_bytes(b"match")
        pin = patch.object(proof, "PIN", sha256(b"test\0match").hexdigest())
        pin.start()
        self.addCleanup(pin.stop)
        self.a, self.b = paint(False), paint(True)
        self.row = dict(proof._sheet(False), file=proof.TEST, id=35,
                        reference=proof.REF, reference_case=proof._sheet(True))
        self.case = self.failed(self.a, self.b)

    def failed(self, actual, expected):
        return self.row | counter_frames.compare(self.row, actual, [("ok", expected)])

    def verify(self, case, values):
        before = deepcopy(case)
        with patch.object(protocol, "run", return_value=[("ok", v) for v in values]) as run:
            result = proof.verify(self.grid, [case])
        self.assertEqual(before, case)
        return result, run

    def test_exact_native_redraw_and_independent_overhang_control(self):
        result, run = self.verify(self.case, [self.a, self.b, self.a])
        self.assertEqual(self.case["differing_pixels"], 153)
        self.assertEqual(result[35]["panels"], [1, 2, 7])
        self.assertEqual(result[35]["actual_rects"][1], [93, 95, 177, 17])
        self.assertEqual(result[35]["reference_rects"][1], [93, 95, 180, 17])
        original, match, control = run.call_args.args[0]
        self.assertEqual(original, self.row)
        self.assertEqual(match, self.row["reference_case"])
        changed = deepcopy(match)
        for i in [1, 2, 7]:
            sub = changed["children"][i]["children"][10]
            sub["template"] = sub["template"].replace("repeat(7, 30px)", "repeat(6, 30px) 27px")
        self.assertEqual(changed, control)

    def test_either_source_or_input_change_blocks_before_replay(self):
        for path in (proof.REF, proof.TEST):
            file = self.grid/path
            old = file.read_bytes()
            file.write_bytes(old+b"!")
            self.verify(self.case, [])[1].assert_not_called()
            file.write_bytes(old)
        for ref in (False, True):
            changed = deepcopy(self.case)
            side = changed["reference_case"] if ref else changed
            side["children"][7]["children"][-1]["children"][0]["right"] = 1
            self.verify(changed, [])[1].assert_not_called()
        self.verify(self.case | dict(native_error=True), [])[1].assert_not_called()

    def test_reject_same_count_at_wrong_edge_and_shared_wrong_paint(self):
        # 183 vs 180 also gives 51px, but on the wrong side of the match.
        bad = self.a.replace("93 95 177 17", "93 95 183 17")
        case = self.failed(bad, self.b)
        self.assertEqual(case["differing_pixels"], 153)
        self.assertEqual(self.verify(case, [bad, self.b, bad])[0], {})
        a, b = [v.replace("33 14 240 23", "33 14 239 23") for v in (self.a, self.b)]
        self.assertEqual(self.verify(self.failed(a, b), [a, b, a])[0], {})
        # An extra identical command on both sides must not pass even
        # when neither rendered image or the pixel delta changes.
        a, b = [v + " 0 0 1 1 0 0 0" for v in (self.a, self.b)]
        self.assertEqual(self.failed(a, b), self.case)
        self.assertEqual(self.verify(self.case, [a, b, a])[0], {})

    def test_reject_missing_or_mutated_control_and_stale_raw_case(self):
        for values in ([self.a, self.b], [self.a, self.b, self.b],
                       [self.a, self.b, self.a.replace(" ff", " fe", 1)]):
            self.assertEqual(self.verify(self.case, values)[0], {})
        for field in ("actual", "frame_sizes", "error", "first_difference", "resolved_tracks"):
            self.assertEqual(self.verify(self.case | {field: None}, [self.a, self.b, self.a])[0], {})


if __name__ == "__main__":
    unittest.main()
