"""Full-document Grid mutations: one native request, two ordered layout flushes."""
from copy import deepcopy
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import evaluate, protocol, relayout, relayout_mutations
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class MutationGuardTest(unittest.TestCase):
    def test_only_audited_scripts_are_eligible(self):
        for name in (relayout.MUTATIONS, relayout.CHROME_CRASH):
            with self.subTest(name=name), tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp) / name
                path.write_text("<script>test(()=>{document.body.offsetTop;});</script>")
                with self.assertRaisesRegex(ValueError, "unreviewed"):
                    relayout.cases(path, name)

    def test_mutation_state_has_a_separate_native_owner(self):
        dispatch = (ROOT / "tests/ui/grid_wpt_relayout.hpp").read_text(encoding="utf8")
        native = (ROOT / "tests/ui/grid_wpt_mutations.hpp").read_text(encoding="utf8")
        self.assertIn('#include "grid_wpt_mutations.hpp"', dispatch)
        self.assertNotIn("class MutationFrame", dispatch)
        self.assertNotIn("data-expected", native)
        self.assertIn("grid.set_grid_template(", native)
        self.assertIn("grid.children().clear();", native)
        self.assertIn("replace_text(", native)
        self.assertIn("make_unique<LabelElement>", native)
        self.assertEqual(Path(relayout_mutations.__file__),
                         ROOT / "scripts/dev/grid_wpt_support/relayout_mutations.py")


@unittest.skipUnless((GRID / relayout.MUTATIONS).exists(), "pinned WPT cache not populated")
class PinnedBodyTest(unittest.TestCase):
    def case(self, name):
        native, = relayout.cases(GRID / name, name)
        self.assertEqual((native["kind"], native["property"], native["phases"]),
                         ("relayout", "mutations", 2))
        return native

    def test_all_eight_targets_in_document_order(self):
        case = self.case(relayout.MUTATIONS)
        self.assertEqual(case["to"].split("\x1e"), [
            "constraints", "template", "template", "constraints",
            "text", "constraints", "template", "inner-html"])
        self.assertEqual(case["assertions"], 8)
        frames = case["children"]
        self.assertEqual(len(frames), 8)
        self.assertEqual([len(frame["children"]) for frame in frames], [1, 1, 1, 1, 2, 1, 1, 2])
        self.assertEqual((frames[0]["frame_width"], frames[0]["new_width"]), (50, 10))
        self.assertIn("align-items:start", frames[1]["template"])
        self.assertIn("align-items:stretch", frames[1]["declarations"])
        self.assertIn("grid-template-rows:30px", frames[2]["declarations"])
        self.assertEqual((frames[3]["frame_height"], frames[3]["new_height"]), (50, 10))
        self.assertNotIn("height_percent", frames[3])
        old, new = frames[4]["children"]
        self.assertEqual((old["max_content"], new["max_content"]), (50, 170))
        self.assertEqual((frames[5]["height_percent"], frames[5]["frame_height"],
                          frames[5]["new_height"]), (100, 100, 50))
        self.assertIn("grid-template-columns:20%", frames[6]["declarations"])
        self.assertEqual(frames[7]["children"][1]["max_content"], 70)
        self.assertEqual(case["expected"], ["40 50 30 10 30 50 30 40"])
        for bad in ("40 50 30 10 30 50 30", "40 50 30 10 30 50 30 41", "no crash"):
            self.assertEqual(evaluate.compare(case, ("ok", bad), [])["status"], "failed")

    def test_expected_heights_are_not_a_native_input(self):
        original = self.case(relayout.MUTATIONS)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / relayout.MUTATIONS
            source = (GRID / relayout.MUTATIONS).read_text(encoding="utf8")
            path.write_text(source.replace("data-expected-height='40'", "data-expected-height='91'")
                             .replace('data-expected-height="30"', 'data-expected-height="97"'),
                             encoding="utf8")
            changed = relayout_mutations.extrinsic(path)
            self.assertNotEqual(changed["expected"], original["expected"])
            self.assertEqual(protocol.request(0, changed), protocol.request(0, original))
            with self.assertRaisesRegex(ValueError, "unreviewed"):
                relayout.cases(path, relayout.MUTATIONS)
            # Even independently of byte verification, never partially
            # handle a JS mutation or accept unmodeled HTML insertion.
            for before, after in (('style.width', 'style.color'), ("mutateContent();", "evil();"),
                                  ("x x x x</div>\";", "<img/></div>\";"),
                                  ("done();", "assert_true(false); done();")):
                with self.subTest(after=after), self.assertRaises(ValueError):
                    path.write_text(source.replace(before, after), encoding="utf8")
                    relayout_mutations.extrinsic(path)

    def test_crash_requires_a_real_anonymous_text_item_and_two_flushes(self):
        case = self.case(relayout.CHROME_CRASH)
        self.assertEqual(case["declarations"], "display:inline-grid;align-items:end")
        self.assertEqual(case["to"], "display:inline-grid")
        self.assertEqual(case["underlying"], "text")
        self.assertTrue(case["context"]["anonymous_text"])
        self.assertEqual(case["expected"], ["no crash"])
        self.assertEqual(evaluate.compare(case, ("error", "no crash"), [])["status"], "failed")
        other = deepcopy(case)
        other["underlying"] = ""
        self.assertNotEqual(protocol.request(0, case), protocol.request(0, other))


if __name__ == "__main__":
    unittest.main()
