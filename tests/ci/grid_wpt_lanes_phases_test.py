"""Grid Lanes updates are independent native snapshots, never executed scripts."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, geometry, lanes_geometry, lanes_phases, protocol

NAME = "grid-lanes/invalidation/example.html"
DOM = '<div id="grid"><div id="a" data-offset-x="0"></div><div id="b" data-offset-x="10"></div></div>'
ADD = """function testInsertChild() {
    checkLayout("#grid", false);
    var newItem = document.createElement("div"); newItem.id = "c";
    newItem.style.cssText = "height: 4px;";
    var grid = document.getElementById("grid");
    grid.insertBefore(newItem, document.getElementById("b"));
    document.getElementById("c").setAttribute("data-offset-x", "10");
    document.getElementById("b").setAttribute("data-offset-x", "20");
    checkLayout("#grid", true);
} testInsertChild();"""
REMOVE = """function testRemoveChild() {
    checkLayout("#grid", false);
    document.getElementById("a").remove();
    document.getElementById("b").setAttribute("data-offset-x", "0");
    checkLayout("#grid", true);
} testRemoveChild();"""
TABLE = """function setItems(itemsData) {
    for (var data of itemsData) {
        var item = document.getElementById(data.id);
        item.setAttribute("data-expected-height", data.height);
        item.setAttribute("data-offset-x", data.x);
        item.setAttribute("data-offset-y", data.y);
    }
}
function testDirection() {
    var gridLanes = document.getElementById("grid");
    gridLanes.style.gridTemplateRows = "repeat(2, 10px)";
    setItems([{id:"a", height:"10", x:"0", y:"0"}]);
    checkLayout("#grid", false);
    gridLanes.style.gridLanesDirection = "row track-reverse";
    gridLanes.style.gridTemplateAreas = '"alpha" "beta"';
    document.getElementById("a").style.gridArea = "alpha";
    setItems([{id:"a", height:"10", x:"0", y:"10"}]);
    checkLayout("#grid", true);
} testDirection();"""
COLUMNS = """function testLayout(gridElementID, columns, expectedWidth, last = false) {
    var gridLanesElement = document.getElementById(gridElementID);
    gridLanesElement.style.gridTemplateColumns = columns;
    var gridLanesItem = gridLanesElement.children[0];
    gridLanesItem.setAttribute("data-expected-width", expectedWidth);
    checkLayout("#" + gridElementID, last);
}
function updateColumns() {
    testLayout("grid", "50px", "50"); testLayout("other", "1fr", "300"); done();
} updateColumns();"""


class LanePhasesTest(unittest.TestCase):
    def document(self, script, dom=DOM):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "a.html"
            path.write_text(dom + "<script>setup({explicit_done:true});" + script + "</script>", encoding="utf8")
            return lanes_phases.Document(path, path.parent)

    def test_child_order_and_metrics_are_isolated(self):
        for script, ids, offsets in [(ADD, "acb", ["0", "10", "20"]), (REMOVE, "b", ["0"])]:
            document = self.document(script)
            (_, first), (_, second) = lanes_phases.stages(document)
            self.assertEqual(first, document.nodes)
            self.assertEqual("".join(n["attrs"]["id"] for n in second[1:]), ids)
            self.assertEqual([n["attrs"]["data-offset-x"] for n in second[1:]], offsets)
            second[-1]["attrs"].clear()
            self.assertEqual(first[-1]["attrs"]["data-offset-x"], "10")

    def test_per_phase_template_and_placement(self):
        (_, first), (_, second) = lanes_phases.stages(self.document(TABLE))
        self.assertEqual(first[0]["style_changes"], [("grid-template-rows", "repeat(2, 10px)")])
        self.assertEqual(second[0]["style_changes"][1], ("grid-lanes-direction", "row track-reverse"))
        self.assertEqual(second[1]["style_changes"], [("grid-area", "alpha")])
        self.assertEqual([n[1]["attrs"]["data-offset-y"] for n in (first, second)], ["0", "10"])
        dom = DOM + '<div id="other"><div></div></div>'
        (x, left), (y, right) = lanes_phases.stages(self.document(COLUMNS, dom))
        self.assertEqual((x, y), ("#grid", "#other"))
        self.assertNotIn("style_changes", left[3])
        self.assertEqual(right[3]["style_changes"], [("grid-template-columns", "1fr")])
        self.assertEqual(right[4]["attrs"]["data-expected-width"], "300")

    def test_end_to_end_requests_identify_replay(self):
        def computed(inputs, browser):
            self.assertEqual([r["selector"] for r in inputs], ["#grid", "#grid"])
            self.assertNotIn("testInsertChild", cascade.page(inputs))
            container = {"display": "grid-lanes", "grid-template-columns": "repeat(3, 10px)",
                         "position": "relative", "selected": True, "width": "max-content"}
            return [[dict(container), *[dict(height="4px") for _ in r["nodes"][1:]]] for r in inputs]

        def collect(source):
            with patch.object(lanes_phases, "Document", return_value=self.document(source)), \
                    patch.object(cascade, "computed_styles", side_effect=computed):
                return geometry.collect(Path("."), [NAME], object())[NAME]
        cases = collect(ADD)
        self.assertEqual([c["layout_phase"] for c in cases], [1, 2])
        self.assertEqual([len(c["children"]) for c in cases], [2, 3])
        self.assertEqual(cases[1]["layout_replay"], "inert-snapshot")
        self.assertIn("inline-size:max-content", cases[1]["declarations"])
        changed = collect(ADD.replace('"20"', '"99"'))[1]
        self.assertNotEqual(cases[1]["checks"], changed["checks"])
        self.assertEqual(protocol.request(0, cases[1]), protocol.request(0, changed))

    def test_unknown_statements_and_unsupported_phases_fail_closed(self):
        for script in (ADD + "bad();", ADD.replace("false", "true"), ADD.replace('"c"', '"b"'),
                       REMOVE.replace("true", "false"), REMOVE.replace('("a")', '("missing")'),
                       COLUMNS.replace("children[0]", "children[1]"),
                       TABLE.replace("data.x", "data.y"), TABLE.replace('"10"', "fn()"),
                       TABLE.replace("gridLanesDirection", "background"),
                       TABLE.replace('x:"0"', 'x:"0",z:"0"')):
            with self.subTest(script=script), self.assertRaises(ValueError):
                lanes_phases.stages(self.document(script))
        for dom in (DOM.replace("<div", "<div onclick='foo()'"), DOM + "<script>noop()</script>"):
            with self.assertRaises(ValueError):
                self.document(ADD, dom)
        nodes = self.document(ADD).nodes
        for styles in (None, [], [dict(display="grid-lanes", selected=True), {}, {}]):
            with self.assertRaises(ValueError):
                lanes_geometry.phase(nodes, styles)


if __name__ == "__main__":
    unittest.main()
