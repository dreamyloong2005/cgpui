"""No arbitrary JS, CSSOM replay or expected-value feedback for custom Lanes tests."""
from collections import Counter
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import evaluate, parsing_lanes as lanes, programs, protocol
from grid_wpt_support.corpus import CACHE
from grid_wpt_support.definition_sources import Statements

PARSING = CACHE / "upstream/css/css-grid/grid-lanes/tentative/parsing"


class LanesGuardTest(unittest.TestCase):
    def test_reject_unreviewed_names_or_programs(self):
        with tempfile.TemporaryDirectory() as tmp:
            for name in (*lanes.DIGESTS, "grid-lanes-shorthand-other.html"):
                path = Path(tmp) / name
                path.write_text('<script>testValidGridLanes("none");</script>')
                with self.subTest(name=name), self.assertRaisesRegex(ValueError, "unreviewed"):
                    lanes.cases(path)

    def test_reject_unknown_assignments_and_multiple_declarations(self):
        for name, value in (("display", "grid"), ("gridTemplateRows", "1px; color:red"),
                            ("gridLanes", "1px !important"), ("gridLanes", ""),
                            ("gridLanes", ["1px"])):
            with self.subTest(name=name, value=value), self.assertRaises(ValueError):
                lanes._write(name, value)


@unittest.skipUnless((PARSING / lanes.VALID).exists(), "pinned WPT cache not populated")
class LaneProgramsTest(unittest.TestCase):
    def rows(self, name):
        rows = programs.extract(PARSING / name, "grid-lanes/tentative/parsing/" + name,
                                {"type": "testharness"})
        lines = (PARSING / name).read_text(encoding="utf8").splitlines()
        for row in rows:
            self.assertEqual(row["context"], {"grid_profile": 1})
            self.assertNotIn("cssom_helper", row)
            self.assertTrue(lines[row["line"] - 1].strip().startswith(("test", "assert_equals")))
            self.assertEqual(evaluate.compare(row, ("ok", ""), [])["status"], "failed")
        return rows

    def test_computed_important_and_default_value(self):
        rows = self.rows(lanes.VALID)
        self.assertEqual(Counter(r["kind"] for r in rows), dict(computed=12, specified=36, longhands=9))
        self.assertEqual(rows[0]["declarations"], 'grid-lanes:"test" max-content row !important')
        self.assertEqual(rows[0]["expected"], ['"test" max-content row'])
        self.assertEqual(rows[1]["declarations"], 'grid-lanes:column fill-reverse "a" calc(10px)')
        self.assertEqual(rows[1]["expected"], ['"a" 10px column fill-reverse'])
        self.assertEqual(rows[6]["expected"], ['"a b" 10px 20px row'])
        self.assertEqual(rows[8]["expected"], ["repeat(5, auto) row"])

    def test_each_shorthand_sets_exactly_four_roundtrippable_longhands(self):
        rows = self.rows(lanes.VALID)[12:]
        properties = sorted(lanes.LONGHANDS.values())
        for i in range(0, len(rows), 5):
            *getters, assigned = rows[i:i+5]
            self.assertEqual([c["property"] for c in getters], properties)
            self.assertTrue(all(c["roundtrip"] and c["line"] == assigned["line"] and
                                c["declarations"] == assigned["declarations"] for c in getters))
            self.assertEqual(assigned["expected"], [" ".join(properties)])
            self.assertEqual(assigned["kind"], "longhands")
            extra = assigned["expected"][0] + " grid-lanes-pack"
            self.assertEqual(evaluate.compare(assigned, ("ok", extra), [])["status"], "failed")
        self.assertEqual([c["expected"][0] for c in rows[15:19]],
                         ["row", '"b" "b" "a"', "none", "1fr 2fr 3fr"])

    def test_style_and_computed_getters_keep_callback_order(self):
        rows = self.rows(lanes.SERIALIZATION)
        self.assertEqual([r["kind"] for r in rows], ["specified"] * 8 + ["computed"] * 7)
        self.assertEqual(rows[2]["declarations"],
                         "grid-template-rows:10px 20px;grid-template-columns:10% 20%;"
                         "grid-template-areas:none;grid-lanes-direction:row")
        self.assertIn("calc(0.5em + 10px)", rows[5]["expected"][0])
        self.assertEqual(rows[8]["declarations"], "grid-lanes:normal 100px;grid-template-rows:200px")
        self.assertEqual(rows[8]["expected"], ["100px normal"])
        self.assertEqual(rows[9]["expected"], ["200px normal"])
        self.assertEqual(rows[13]["declarations"], 'grid-lanes:"a b" 100px column;grid-template-areas:"c d"')
        self.assertEqual(rows[-1]["declarations"],
                         "grid-template-columns:10px;grid-lanes-direction:column;grid-lanes:row 100px")

    def test_descriptions_and_expected_strings_are_not_native_inputs(self):
        src = (PARSING / lanes.SERIALIZATION).read_text(encoding="utf8")
        script = src.split("<script>")[1].split("</script>")[0]

        def parse(text):
            return list(lanes._serialization(Statements(text, 1)))

        original = parse(script)[-1]
        other = parse(script.replace("then grid-lanes:", "then grid:")
                      .replace('"100px row"', '"123px column"'))[-1]
        self.assertNotEqual(original["expected"], other["expected"])
        self.assertEqual(protocol.request(0, original), protocol.request(0, other))
        for edit in ('element.style.color = "red";', "alert(1);", 'element.style.gridLanes = value;'):
            with self.subTest(edit=edit), self.assertRaises(ValueError):
                parse(script.replace('element.style.gridLanes = "row 100px";', edit))


if __name__ == "__main__":
    unittest.main()
