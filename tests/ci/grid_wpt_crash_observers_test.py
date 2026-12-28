"""Keep the cross-SVG graph, sibling text edit and both frame boundaries."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import corpus, crash_observers, crashtests, protocol

GRID = corpus.CACHE / "upstream" / corpus.GRID
NAME = crash_observers.NAME


@unittest.skipUnless((GRID / NAME).is_file(), "requires local pinned WPT")
class ObserverCrashTest(unittest.TestCase):
    def test_cross_viewport_references_and_mutation(self):
        case, = crashtests.collect(GRID, [NAME], None)[NAME]
        self.assertEqual(case["property"], "svg-observers")
        self.assertEqual(case["kind"], "crash")
        self.assertEqual(case["expected"], ["no crash"])
        self.assertEqual(case["declarations"], "display:grid;grid-template-columns:100px;align-items:start")
        self.assertEqual(case["context"]["frames"], 2)
        self.assertEqual(case["context"]["template"], "sibling")
        self.assertEqual((case["underlying"], case["to"]), ("x", "x"))
        nodes = [case["context"], *case["children"]]
        gradient, = [b for b in nodes if b.get("linearGradient")]
        path, = [b for b in nodes if b.get("path")]
        text, = [b for b in nodes if b.get("textPath")]
        self.assertEqual(gradient["template"], "#item")
        self.assertEqual(path["template"], "url(#paint)")
        self.assertEqual((path["horizontal"], path["vertical"]), (90, 35))
        self.assertEqual(text["template"], "#curve")
        self.assertEqual(gradient["parent"], path["parent"])
        owner = text
        for kind in ("text", "defs", "svg", "div", "div"):
            owner = nodes[owner["parent"]]
            self.assertTrue(owner[kind])
        self.assertEqual(owner["declarations"], "grid")
        self.assertEqual(nodes[-1]["template"], "x")
        self.assertIs(nodes[nodes[-1]["parent"]], owner)
        self.assertIn(b'<textPath href="#curve">x'.hex(), protocol.request(0, case))

    def test_altered_script_and_reference_do_not_fall_back_to_static_layout(self):
        data = (GRID / NAME).read_bytes()
        with tempfile.TemporaryDirectory() as d:
            for token in (b'await new Promise', b'#curve', b'firstChild.data', b'#item', b'url(#paint)'):
                self.assertIn(token, data)
                (Path(d) / NAME).write_bytes(data.replace(token, b"", 1))
                row, = crashtests.collect(Path(d), [NAME], None)[NAME]
                self.assertEqual(row["kind"], "unsupported")


if __name__ == "__main__":
    unittest.main()
