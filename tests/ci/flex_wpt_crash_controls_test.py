"""The authored crash trigger must be present in the native request and response."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, crash


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class CrashControls(unittest.TestCase):
    folder = corpus.CACHE / "upstream" / corpus.FLEX

    def case(self, name, replace=None):
        path = self.folder / name
        row = dict(type="crashtest", references=[], urls=["/css/css-flexbox/" + name])
        with tempfile.TemporaryDirectory() as directory:
            if replace:
                html = path.read_text(encoding="utf-8")
                path = Path(directory) / "css-flexbox" / name
                path.parent.mkdir()
                self.assertIn(replace[0], html)
                path.write_text(html.replace(*replace), encoding="utf-8")
            case, = crash.collect(path, row)
        return case

    def test_native_control_wraps_its_percentage_child(self):
        name = "button-column-wrap-crash.html"
        case = self.case(name)
        request, = case["requests"]
        self.assertIn(b"flex-flow: column wrap;".hex(), request)
        self.assertIn("flex_button 1", request)
        self.assertIn("width_percent 20.0", request)
        self.assertIn("min_width 10.0", request)
        self.assertEqual(crash.compare(case, ["3 0 1 0"])["status"], "failed")
        self.assertEqual(crash.compare(case, ["3 0 1 0 button"])["status"], "passed")
        self.assertEqual(self.case(name, ("flow-root", "contents"))["kind"], "unsupported")

    def test_real_span_is_appended_after_forced_orthogonal_layout(self):
        name = "orthogonal-flex-item-crash.html"
        case = self.case(name)
        request, = case["requests"]
        self.assertTrue(request.startswith("100 100 "))
        self.assertIn("@orthogonal 12", request)
        self.assertIn("@move-first 12", request)
        self.assertIn("@span", request)
        self.assertIn(b"writing-mode: horizontal-tb;".hex(), request)
        self.assertEqual(crash.compare(case, ["3 2 1 0 move-first"])["status"], "failed")
        self.assertEqual(crash.compare(case, ["3 2 2 0 move-first"])["status"], "passed")
        self.assertEqual(self.case(name, ("appendChild", "removeChild"))["kind"], "unsupported")
        self.assertEqual(self.case(name, ("document.body.offsetTop;", ""))["kind"], "unsupported")

    def test_real_overflow_requires_an_unbroken_word_and_absolute_descendant(self):
        name = "position-relative-with-scrollable-with-abspos-crash.html"
        case = self.case(name)
        request, = case["requests"]
        self.assertRegex(request, r"positioned 1 width 80.0 .*@scroll-auto .*@unbreakable .*absolute 1")
        self.assertEqual(crash.compare(case, ["6 2 1 0 scroll-auto"])["status"], "passed")
        self.assertEqual(crash.compare(case, ["6 2 1 0"])["status"], "failed")
        self.assertEqual(self.case(name, ("position:absolute", "position:relative"))["kind"], "unsupported")

    def test_zero_size_requires_forced_gutter_and_native_measurement(self):
        for name, op in (("negative-available-size-crash.html", "gutter-x"),
                         ("zero-content-size-with-scrollbar-crash.html", "gutter-both")):
            case = self.case(name)
            self.assertIn("@" + op, case["requests"][0])
            self.assertEqual(crash.compare(case, ["2 1 1 0"])["status"], "failed")
            self.assertEqual(self.case(name, ("scroll;", "auto;"))["kind"], "unsupported")


if __name__ == "__main__":
    unittest.main()
