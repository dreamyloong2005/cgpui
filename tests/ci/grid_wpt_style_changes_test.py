"""Stage-by-stage Grid geometry extraction, with no JS runtime or network."""

from copy import deepcopy
from html.parser import HTMLParser
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support.corpus import CACHE
from grid_wpt_support.style_changes import stages

ALIGNMENT = CACHE / "upstream/css/css-grid/alignment"


def node(name, parent=-1, **attrs):
    return dict(tag="div", attrs={"id": name, **attrs}, parent=parent, line=12, text="XX")


class _Ids(HTMLParser):
    """Minimal target map, independent of the geometry adapter."""

    def __init__(self, source):
        super().__init__()
        self.nodes = []
        self.feed(source)
        self.close()

    def handle_starttag(self, tag, attrs):
        if "id" in dict(attrs):
            self.nodes.append(dict(tag=tag, attrs=dict(attrs), parent=-1,
                                   line=self.getpos()[0], text=""))


class GridWptStyleChangesTest(unittest.TestCase):
    def read(self, statements, nodes, suffix=""):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "test.html"
            path.write_text("""<script src="support/style-change.js"></script>
<script>setup({ explicit_done: true });
function runTest() {
""" + statements + "\ndone();\n}" + suffix + '</script><body onload="runTest()">',
                            encoding="utf-8")
            return stages(path, nodes)

    def test_single_target_persistent_class_and_independent_snapshots(self):
        nodes = [node("grid"), node("item", 0, **{"class": "box", "data-expected-width": "100"})]
        initial = deepcopy(nodes)
        stages = self.read("""
            evaluateStyleChange(item, "before", "data-expected-height", 200);
            grid.style.alignItems = "start";
            evaluateStyleChange(item, "after", "data-expected-height", 100);
        """, nodes)
        self.assertEqual(nodes, initial)
        (first, before), (second, after) = stages
        self.assertEqual((first, second), (".before", ".after"))
        self.assertEqual(before[0], initial[0])
        self.assertEqual(after[0]["attrs"]["style"], "align-items: start;")
        self.assertEqual(before[1]["attrs"]["class"], "box before")
        self.assertEqual(after[1]["attrs"]["class"], "box before after")
        self.assertEqual(before[1]["attrs"]["data-expected-height"], "200")
        self.assertEqual(after[1]["attrs"]["data-expected-height"], "100")
        self.assertEqual(after[1]["attrs"]["data-expected-width"], "100")
        self.assertEqual(after[1]["parent"], 0)
        after[1]["attrs"].clear()
        self.assertEqual(before[1]["attrs"]["class"], "box before")
        self.assertEqual(nodes, initial)

    def test_multiple_targets_with_inline_and_named_expectations(self):
        nodes = [node("grid"), node("b", 0), node("a", 0, style="width: 50px; grid-area: 1 / 1;"
                     " align-self: center !important;")]
        (_, before), (_, after) = self.read("""
            let first = {
                a: {'data-offset-y': 0, 'data-expected-height': 50},
                b: {'data-offset-y': 10}
            }
            evaluateStyleChangeMultiple('before', first);
            a.style.alignSelf = 'end';
            b.style.justifySelf = 'baseline';
            evaluateStyleChangeMultiple('after', {
                a: {'data-offset-y': 100},
                b: {'data-offset-y': 0}
            });
        """, nodes)
        self.assertEqual(before[1]["attrs"]["data-offset-y"], "10")
        self.assertEqual(after[1]["attrs"]["data-offset-y"], "0")
        self.assertEqual(after[1]["attrs"]["style"], "justify-self: baseline;")
        self.assertEqual(after[2]["attrs"]["data-offset-y"], "100")
        self.assertEqual(after[2]["attrs"]["data-expected-height"], "50")
        self.assertEqual(after[2]["attrs"]["style"],
                         "width: 50px; grid-area: 1 / 1; align-self: end;")

    def test_unrecognized_code_rejects_entire_fixture(self):
        check = "evaluateStyleChange(item, 'before', 'data-offset-x', 0);"
        for statement in ("unknown.style.alignItems = 'end';",
                          "item.style.position = 'static';",
                          "item.style.alignSelf = getValue();",
                          "evaluateStyleChangeMultiple('after', missing);",
                          "evaluateStyleChange(item,'after','style',100);",
                          "if (false) { " + check + " }"):
            with self.subTest(statement=statement), self.assertRaises(ValueError):
                self.read(check + statement, [node("item")])
        with self.assertRaises(ValueError):
            self.read(check, [node("item"), node("item")])
        with self.assertRaises(ValueError):
            self.read(check, [node("item")], suffix="runSomethingElse();")

    @unittest.skipUnless(ALIGNMENT.is_dir(), "pinned WPT cache not populated")
    def test_all_pinned_style_change_fixtures(self):
        files = observations = checks = 0
        for path in sorted(ALIGNMENT.glob("*.html")):
            source = path.read_text(encoding="utf-8")
            if "support/style-change.js" not in source:
                continue
            files += 1
            nodes = _Ids(source).nodes
            snapshots = stages(path, nodes)
            self.assertEqual([s for s, _ in snapshots], [".before", ".after"], path)
            for selector, state in snapshots:
                self.assertEqual(len(state), len(nodes), path)
                for target in state:
                    attrs = target["attrs"]
                    if selector[1:] in attrs.get("class", "").split():
                        observations += 1
                        checks += sum(k.startswith("data-") for k in attrs)
        self.assertEqual((files, observations, checks), (52, 152, 398))


if __name__ == "__main__":
    unittest.main()
