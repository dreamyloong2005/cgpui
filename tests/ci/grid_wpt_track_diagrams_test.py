"""Script recognition must retain DOM order, paint inputs and every track check."""
from collections import Counter
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import track_diagrams
from grid_wpt_support.corpus import CACHE
from grid_wpt_support.reftest_header import DiagramFixture, stylesheet

GRID = CACHE / "upstream/css/css-grid"
SIMPLE = "subgrid/line-names-001.html"
LANES = "grid-lanes/subgrid/grid-subgridded-to-grid-lanes/"
SCRIPT = r"""<script>
  const expectedResults = [
    "subgrid [x] [] [x] []",
  ];
  [...document.querySelectorAll('.subgrid')].forEach(function(subgrid, i) {
    let actual = window.getComputedStyle(subgrid)['grid-template-columns'];
    let expected = expectedResults[i];
    if (actual != expected) {
      let err = "Unexpected getComputedStyle value for subgrid " + i + " with className '" + subgrid.className + "':" +
      " Actual: \"" + actual + "\", Expected: \"" + expected + "\"";
      document.body.appendChild(document.createTextNode(err));
    }
  });
</script>"""
HTML = """<html><head><style>.grid { display:grid; }</style></head><body>
<div class="grid"><x>label</x>
  <div class="test subgrid" style="display:grid"><x>x</x></div>
</div>
""" + SCRIPT + "\n</body></html>"


class TrackDiagramTest(unittest.TestCase):
    def extract(self, text, name=SIMPLE):
        with tempfile.TemporaryDirectory() as tmp:
            grid = Path(tmp) / "css-grid"
            path = grid / name
            path.parent.mkdir(parents=True)
            path.write_text(text, encoding="utf8")
            return track_diagrams.source(path, grid)

    def test_only_paired_scripted_diagrams_are_admitted(self):
        for name in (SIMPLE, "subgrid/repeat-auto-fill-006.html",
                     LANES+"track-sizing/row-subgrid-auto-fit-001.tentative.html"):
            self.assertTrue(track_diagrams.matches(Path(name)))
            self.assertTrue(track_diagrams.matches(GRID / name))
        for name in ("line-names-001.html", "subgrid/line-names-001-ref.html",
                     "other/"+SIMPLE, "subgrid/repeat-auto-fill-009.html",
                     LANES+"track-sizing/row-subgrid-auto-fit-001.html",
                     LANES+"track-sizing/column-subgrid-auto-fill-006.html"):
            self.assertFalse(track_diagrams.matches(Path(name)))
            with self.assertRaises(ValueError):
                self.extract(HTML, name)

    def test_keeps_literal_line_and_static_tree(self):
        fixture = self.extract(HTML)
        self.assertEqual(fixture["track_reads"], [dict(index=2, property="grid-template-columns",
                                                      expected="subgrid [x] [] [x] []", line=7)])
        self.assertEqual(fixture["css"], ".grid { display:grid; }")
        self.assertEqual(fixture["nodes"][1]["text"], "label")
        self.assertEqual(fixture["nodes"][2]["attrs"]["style"], "display:grid")
        self.assertEqual(fixture["nodes"][3]["text"], "x")
        self.assertNotIn("scripts", fixture)
        changed = self.extract(HTML.replace("subgrid [x]", "subgrid  [z]"))
        self.assertEqual(changed.pop("track_reads")[0]["expected"], "subgrid  [z] [] [x] []")
        fixture.pop("track_reads")
        self.assertEqual(changed, fixture)

    def test_never_partially_interprets_a_program(self):
        for old, new in (("!= expected", "== expected"), ("!= expected", "!= expected && false"),
                         ("expectedResults[i]", "expectedResults[0]"),
                         ("actual +", "expected +"), ("err));", "err)); elseBad();"),
                         ("createTextNode(err)", "createTextNode('')"),
                         ("body.appendChild", "body.removeChild"),
                         ("grid-template-columns", "grid-template-rows"),
                         ("grid-template-columns", "width"), (".subgrid'", "div > div'"),
                         ("getComputedStyle(subgrid)", "getComputedStyle(document.body)"),
                         ("<script>", "<script defer>"), ("<script>", "<script></script><script>"),
                         ("</script>", "bad();\n</script>"), ("</script>", "</script><div></div>"),
                         ("</script>", ""), ("<body>", '<body onload="bad()">'),
                         ("<x>x", '<x onclick="bad()">x'), ("test subgrid", "test"),
                         ("test subgrid", "test\u00a0subgrid"),
                         ("<x>label", '<x class="subgrid">label'),
                         ("subgrid [x]", 'subgrid " + hacked() + "[x]'),
                         ('",\n  ];', '",\n    "subgrid []",\n  ];')):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                self.extract(HTML.replace(old, new))

    def test_union_is_deduplicated_in_document_order(self):
        classes = ["subgrid-auto", "subgrid subgrid-auto", "subgrid"] * 10
        nodes = ''.join(f'<div class="{s}"><x></x></div>' for s in classes)
        program = SCRIPT.replace("'.subgrid'", "'.subgrid, .subgrid-auto'")
        values = "".join(f'    "subgrid [x{i}]",\n' for i in range(30))
        program = program.replace('    "subgrid [x] [] [x] []",\n', values)
        name = LANES+"track-sizing/column-subgrid-auto-fill-001.html"
        reads = self.extract(nodes + program, name)["track_reads"]
        self.assertEqual([r["index"] for r in reads], list(range(0, 60, 2)))
        self.assertEqual([r["expected"] for r in reads], [f"subgrid [x{i}]" for i in range(30)])

    @unittest.skipUnless(GRID.is_dir(), "requires the pinned WPT cache")
    def test_pinned_diagrams_preserve_all_nodes_and_authored_checks(self):
        paths = [p for p in GRID.rglob("*.html") if track_diagrams.matches(p)]
        self.assertEqual(len(paths), 20)
        counts = Counter()
        for path in paths:
            with self.subTest(path=path):
                fixture = track_diagrams.source(path, GRID)
                original = DiagramFixture(path, GRID)
                self.assertEqual(fixture["nodes"], original.nodes)
                self.assertEqual(fixture["css"], stylesheet(original.css))
                lines = path.read_text(encoding="utf8").splitlines()
                reads = fixture["track_reads"]
                indices = [r["index"] for r in reads]
                self.assertEqual(indices, sorted(set(indices)))
                for read in reads:
                    self.assertEqual(lines[read["line"]-1].strip(), '"' + read["expected"] + '",')
                    counts[("grid-lanes" in path.parts, read["property"])] += 1
                if "line-names-005" in path.name:
                    self.assertEqual(indices, [i for i, n in enumerate(original.nodes)
                                               if n["tag"] == "div" and n["parent"] != -1])
                if "auto-fill-008" in path.name:
                    with self.assertRaises(ValueError):
                        altered = path.read_text(encoding="utf8").replace('createElement("br")', 'createElement("div")')
                        self.extract(altered, path.relative_to(GRID))
                if "auto-fit" in path.name:
                    self.assertEqual(fixture["nodes"][-1]["attrs"], {"id": "report"})
                    self.assertGreater(max(len(r["expected"]) for r in reads), 900)
                    for old, new in (('id="report"', 'id="other"'), ("report.append", "document.body.append")):
                        with self.assertRaises(ValueError):
                            self.extract(path.read_text(encoding="utf8").replace(old, new), path.relative_to(GRID))
        self.assertEqual(counts, {(False, "grid-template-columns"): 91, (False, "grid-template-rows"): 49,
                                  (True, "grid-template-columns"): 93, (True, "grid-template-rows"): 93})


if __name__ == "__main__":
    unittest.main()
