"""Document crash adapters must preserve insertion targets and the edited range."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, crash


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Documents(unittest.TestCase):
    folder = corpus.CACHE / "upstream" / corpus.FLEX

    def case(self, name, *changes):
        path = self.folder / name
        row = dict(type="crashtest", references=[], urls=["/css/css-flexbox/" + name])
        with tempfile.TemporaryDirectory() as temp:
            if changes:
                source = path.read_text(encoding="utf-8")
                path = Path(temp) / "css-flexbox" / name
                path.parent.mkdir(parents=True)
                for old, new in changes:
                    self.assertIn(old, source)
                    source = source.replace(old, new)
                path.write_text(source, encoding="utf-8")
            case, = crash.collect(path, row)
        return case

    def test_frame_requires_the_script_owner_and_blank_child(self):
        name = "frame-flex-item-crash.html"
        case = self.case(name)
        self.assertIn("append frame padding 100", case["requests"][0])
        self.assertEqual(crash.compare(case, ["initial frame layout blank-document"])["status"], "failed")
        self.assertEqual(crash.compare(case, ["append frame layout blank-document"])["status"], "passed")
        invalid = self.case(name, ("document.body.appendChild", "document.head.appendChild"))
        self.assertEqual(invalid["kind"], "unsupported")
        self.assertNotIn("requests", invalid)

    def test_frameset_uses_document_viewport_and_authored_main_axis_edge(self):
        case = self.case("frameset-crash.html", ("50px solid red", "37px solid red"))
        self.assertIn("@frames 800 600", case["requests"][0])
        self.assertIn("append frameset border-right 37", case["requests"][0])
        static = self.case("inline-flex-frameset-main-axis-crash.html")
        self.assertIn(b"display:inline-flex".hex(), static["requests"][0])
        self.assertIn("initial frameset none 0", static["requests"][0])
        self.assertEqual(crash.compare(static, ["append frameset layout viewport"])["status"], "failed")

    def test_replace_keeps_trailing_whitespace_until_the_edit(self):
        name = "crashtests/insert-text.html"
        case = self.case(name)
        self.assertIn("414120 select-all insert -", case["requests"][0])
        self.assertEqual(crash.compare(case, ["absolute selected relayout"])["status"], "failed")
        self.assertEqual(self.case(name, ("selectall", "undo"))["kind"], "unsupported")
        self.assertEqual(self.case(name, ("inserttext", "delete"))["kind"], "unsupported")

    def test_heading_preserves_update_order_and_non_ascii_character(self):
        name = "inline-flex-editing-with-updating-text-crash.html"
        case = self.case(name)
        expected = "AA\u0605".encode().hex()
        self.assertIn("text-content " + expected + " select-children format-block h1", case["requests"][0])
        self.assertEqual(crash.compare(case, ["inline-flex selected unwrap h1 relayout"])["status"], "failed")
        self.assertEqual(self.case(name, ("selectAllChildren", "removeAllRanges"))["kind"], "unsupported")
        other = self.case("inline-flex-editing-crash.html")
        self.assertIn("4141414141 select-children format-block h5", other["requests"][0])
        self.assertNotIn("text-content", other["requests"][0])
        self.assertEqual(crash.compare(other, ["inline-flex selected unwrap h5 relayout"])["status"], "passed")

    def test_video_is_quirks_only_and_has_neither_controls_nor_intrinsic_dimensions(self):
        name = "fixedpos-video-in-abspos-quirk-crash.html"
        case = self.case(name)
        request, = case["requests"]
        self.assertIn("@media quirks absolute static fixed video no-source no-controls", request)
        self.assertNotIn("300", request)
        self.assertNotIn("150", request)
        self.assertEqual(crash.compare(case, ["quirks absolute fixed default-object"])["status"], "failed")
        for change in [("<video ", "<video controls "), ("<video ", "<video poster='poster.png' "),
                       ("<title>", "<!doctype html><title>"), ("position:fixed", "position:absolute")]:
            case = self.case(name, change)
            self.assertEqual(case["kind"], "unsupported")
            self.assertNotIn("requests", case)


if __name__ == "__main__":
    unittest.main()
