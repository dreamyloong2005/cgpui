"""WPT column flex and empty list hosts: declarations and native references are independent."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, evaluate, geometry, lanes_flex, lanes_list, protocol, wpt_replay

FLEX = """
<p>Automatic minimums</p>
<div><div class="masonry" data-expected-width="80" data-expected-height="40"><div></div></div></div>
<script>checkLayout('.masonry');</script>"""
LISTS = """
<select id="reference" multiple size="2"></select>
<select multiple class="test cis-both" data-expected-client-width="35" data-expected-client-height="42"></select>
<select multiple class="test cis-width" data-expected-client-width="35"></select>
<select multiple size="9" class="test cis-height" data-expected-client-height="42"></select>
<select multiple size="7" class="test cis-width" data-expected-client-width="35"></select>
<script>
const reference = document.getElementById("reference");
const normalWidth = reference.clientWidth;
for (let test of document.querySelectorAll(".test.cis-width")) {
    reference.size = test.size || 4;
    test.dataset.expectedClientHeight = reference.clientHeight;
}
for (let test of document.querySelectorAll(".test.cis-height")) {
    test.dataset.expectedClientWidth = normalWidth;
}
checkLayout('.test');
</script>"""


class ControlHostTests(unittest.TestCase):
    def collect(self, name, page, styles):
        def compute(inputs, browser):
            data, = inputs
            self.assertTrue(data["lanes"])
            self.assertNotIn("reference.clientWidth", cascade.page(inputs))
            self.assertEqual(len(data["nodes"]), len(styles))
            return [styles]

        with tempfile.TemporaryDirectory() as folder, patch.object(cascade, "computed_styles", side_effect=compute):
            path = Path(folder) / name
            path.parent.mkdir(parents=True)
            path.write_text(page, encoding="utf8")
            return geometry.collect(Path(folder), [name], object())[name]

    def flex(self, page=FLEX, **options):
        root = {"display": "grid-lanes", "selected": True, "width": "80px", "aspect-ratio": "2 / 1",
                "grid-template-rows": "auto", "flex-basis": "5px", "overflow-x": "hidden", "overflow-y": "clip"}
        return self.collect(lanes_flex.NAME, page, [{}, {"display": "flex", "flex-direction": "column"},
                                                  {**root, **options}, {"width": "38px", "height": "20px"}])[0]

    def test_flex_queries_keep_each_overflow_axis_and_intrinsic_content(self):
        probe = self.flex()
        self.assertEqual(probe["declarations"], "display:grid-lanes;grid-template-rows:auto")
        self.assertEqual(probe["context"]["declarations"], "aspect-ratio:2 / 1")
        self.assertTrue(probe["context"]["scrollable_x"])
        self.assertFalse(probe["context"]["scrollable_y"])
        self.assertEqual(probe["context"]["flex_basis"], 5)
        self.assertEqual(probe["children"][0]["height"], 20)
        wrong = self.flex(FLEX.replace('"40"', '"60"'))
        self.assertEqual(protocol.request(0, probe), protocol.request(0, wrong))
        self.assertNotEqual(probe["checks"], wrong["checks"])

    def lists(self, page=LISTS, **options):
        common = {"display": "grid-lanes", "selected": True, "contain": "size", **options}
        width = {"contain-intrinsic-width": "35px"}
        height = {"contain-intrinsic-height": "42px"}
        return self.collect(lanes_list.NAME, page, [{"display": "inline-block"},
                            {**common, **width, **height}, {**common, **width}, {**common, **height},
                            {**common, **width}])

    def test_control_references_are_independent_native_queries(self):
        data = self.lists()
        both, width, height, last = data
        self.assertNotIn("reference_case", both)
        self.assertNotIn("value", width["checks"][1])
        self.assertEqual([r["reference_case"]["context"]["list_rows"] for r in data[1:]], [4, 2, 7])
        self.assertEqual(height["context"]["list_rows"], 9)
        self.assertNotIn("inner_height", width["context"])
        self.assertNotIn("inner_width", last["reference_case"]["context"])
        changed = self.lists(LISTS.replace('"35"', '"71"'))
        self.assertEqual([protocol.request(i, r) for i, r in enumerate(data)],
                         [protocol.request(i, r) for i, r in enumerate(changed)])
        # Deliberately change only the reference for one check. A bridge
        # deriving expected values from the measured test would miss this.
        def query(probes):
            self.assertEqual([r["property"] for r in probes], ["list-viewport"] * 4 + ["list-reference"] * 3)
            return [("ok", f"0 0 {w} {h}:0 0 0 0 0 0 0 0") for w, h in
                    [(35, 42), (35, 71), (13, 42), (35, 124), (13, 71.1), (13, 36), (13, 126)]]
        with patch.object(protocol, "run", side_effect=query):
            evaluate.evaluate(data)
        self.assertEqual([r["status"] for r in data], ["passed"] * 3 + ["failed"])
        self.assertEqual(last["differences"][0]["actual"], 124)
        self.assertEqual(list(wpt_replay._rows([last]))[0][2][1][2], "126")

    def test_unsupported_hosts_and_missing_native_reference_fail_closed(self):
        self.assertEqual(self.flex(**{"flex-grow": "1"})["kind"], "unsupported")
        self.assertEqual(self.flex(**{"overflow-x": "visible"})["kind"], "unsupported")
        self.assertEqual(self.lists(contain="layout")[0]["kind"], "unsupported")
        for page in (LISTS.replace("|| 4", "|| 3"), LISTS.replace(" multiple", ""),
                     LISTS.replace('size="7"', 'size="1"'), LISTS.replace("</script>", "bad()</script>")):
            self.assertEqual(self.lists(page)[0]["kind"], "unsupported")
        for refs in ([], [("error", "no control")], [("ok", "0 0 10 0:0 0 0 0 0 0 0 0")]):
            with self.assertRaises(ValueError):
                lanes_list.resolve_reference(self.lists()[1], refs)
            self.assertEqual(evaluate.compare(self.lists()[1], ("ok", ""), refs)["status"], "failed")


if __name__ == "__main__":
    unittest.main()
