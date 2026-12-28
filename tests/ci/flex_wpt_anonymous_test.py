from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import anonymous


class RunTests(unittest.TestCase):
    def setUp(self):
        head = '<!DOCTYPE html><meta charset="utf-8"><title>Words</title>'
        self.page = head + '<link rel="match" href="ref.html"><p>Check</p>'
        self.page += '<div style="display:flex">A <span id="gap"></span>B</div>'
        self.page += '<script>document.body.offsetTop; gap.remove();</script>'
        self.control = head + "<p>Check</p>A B"

    def case(self):
        return anonymous.parse(self.page, self.control, "/test.html", "/ref.html")

    def test_reference_is_not_part_of_the_request(self):
        case = self.case()
        self.assertEqual(anonymous.compare(case, "412042 0 0 30 10")["status"], "passed")
        self.assertEqual(anonymous.compare(case, "4142 0 0 20 10")["status"], "failed")
        self.control = self.control.replace("A B", "A<br>B")
        other = self.case()
        self.assertEqual(anonymous.request(case), anonymous.request(other))
        self.assertEqual(anonymous.compare(other, "41 0 0 10 10;42 10 0 10 10")["status"], "failed")
        self.assertEqual(anonymous.compare(other, "41 0 0 10 10;42 0 10 10 10")["status"], "passed")

    def test_unmatched_mutation_or_missing_geometry(self):
        with self.assertRaises(ValueError):
            anonymous.compare(self.case(), "412042 nan 0 30 10")
        self.page = self.page.replace("gap.remove", "other.remove")
        with self.assertRaises(ValueError):
            self.case()
