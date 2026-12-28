"""Keep the whole overflowing child or its native padding clip, as authored."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class MinimumItemInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)

    def case(self, name, index):
        case, = reference.collect(self.folder / name, self.rows[name])
        for key in ("boxes", "expected", "replaced_controls"):
            case[key] = [case[key][index]]
        case["surface"]["replaced"] = [case["surface"]["replaced"][index]]
        return case

    def test_padding_clip_not_border_clip(self):
        raw = ("0 0 0 30 44 0 0 30 44 2 2 80 40 |30 44 2 "
               "0 0 30 44 B 2 8388736 -1 1 0 0 30 44 2 2 80 40 8421504 ")
        for name in ("flexbox-min-width-auto-003.html", "flexbox-min-width-auto-004.html"):
            for i in range(1, 4):
                case = self.case(name, i)
                query, = protocol.requests(case)
                self.assertTrue(query.startswith("paint observed "))
                self.assertEqual(protocol.requests(dict(case, expected=None, replaced_controls=None)), [query])
                def run(clip):
                    return evaluate.compare(case, [("ok", raw + clip)])
                result = run("1 2 2 26 40")
                self.assertEqual(result["status"], "passed")
                self.assertEqual(result["replaced_ink"][0]["draws"][1]["clip"], [2, 2, 26, 40])
                for clip in ("1 0 0 30 44", "0", "1 2 2 25 40"):
                    wrong = run(clip)
                    self.assertEqual(wrong["status"], "failed")
                    self.assertEqual(wrong["actual"], result["actual"])
                    self.assertFalse(wrong["replaced_ink"][0]["match"])
                for bad in ("1 2 2 -1 40", "1 2 2 26", "1 nan 2 26 40", "0 1"):
                    with self.assertRaises(ValueError):
                        run(bad)

    def test_visible_descendant_is_not_clipped_on_the_short_axis(self):
        case = self.case("flexbox-min-height-auto-001.html", 2)
        raw = ("0 0 0 14 1 0 0 14 54.0999985 2 2 10 80 |14 1 2 "
               "0 0 14 54.0999985 B 2 8388736 -1 0 2 2 10 80 8421504 ")
        result = evaluate.compare(case, [("ok", raw + "0")])
        self.assertEqual(result["status"], "passed")
        self.assertEqual(result["replaced_ink"][0]["viewport"], [0, 0, 14, 82])
        clipped = evaluate.compare(case, [("ok", raw + "1 0 0 14 54")])
        self.assertEqual(clipped["status"], "failed")
        change = deepcopy(case)
        change["replaced_controls"][0]["items"][-1]["fill"] = 0xff0000
        self.assertEqual(evaluate.compare(change, [("ok", raw + "0")])["status"], "failed")
        with self.assertRaises(ValueError):
            evaluate.compare(case, [("ok", raw.replace("2 2 10 80 8421504", "2 3 10 80 8421504") + "0")])
