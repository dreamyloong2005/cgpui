"""CSS containing-block and descendant inputs must not depend on WPT answers."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import fixtures, layout_hosts, protocol


class PositionHostTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(tag="div", text="", parent=i - 1, line=i + 1, attrs={})
                      for i in range(3)]
        self.nodes[2]["attrs"]["data-expected-width"] = "999"
        self.styles = [dict(display="grid", position="relative", selected=True),
                       {}, {"width": "50%", "height": "25%"}]

    def case(self):
        result, = layout_hosts.cases(self.nodes, self.styles)
        return result

    def test_percentages_are_resolved_only_by_native_child(self):
        case = self.case()
        parent, child = protocol.flatten(case["children"])
        self.assertEqual(parent, {"percent_host": True, "child_count": 1, "declarations": ""})
        self.assertEqual(child, {"width_percent": 50, "height_percent": 25, "declarations": ""})
        self.assertEqual(case["checks"][0]["index"], 2)
        self.nodes[2]["attrs"]["data-expected-width"] = "250"
        self.assertEqual(protocol.request(0, case), protocol.request(0, self.case()))
        self.styles[2]["width"] = "101%"
        self.assertEqual(self.case()["kind"], "unsupported")

    def test_external_containing_block(self):
        self.styles = [dict(position="relative", width="350px", height="120px", selected=True),
                       {"display": "grid", "margin-top": "17px", "margin-left": "4px",
                        "border-top-width": "3px", "border-left-width": "5px"},
                       dict(position="absolute", width="60%")]
        child, = self.case()["children"]
        self.assertEqual(child, dict(absolute=True, width_percent=60, cb_x=-9, cb_y=-3,
                                     cb_width=350, cb_height=120, declarations=""))
        self.styles[0]["padding-left"] = "8px"
        self.assertEqual(self.case()["kind"], "unsupported")

    def test_translation_is_not_an_offset(self):
        self.styles[0]["transform"] = "translate(10px, 20px)"
        self.styles[2].update(position="fixed", left="10%")
        case = self.case()
        host, leaf = protocol.flatten(case["children"])
        self.assertTrue(host["block_anchor"])
        self.assertTrue(leaf["absolute"])
        self.assertEqual(leaf["declarations"].strip(";"), "left:10%")
        self.assertNotIn("translate", case["declarations"])
        self.assertEqual(self.styles[2]["position"], "fixed")
        self.styles[0]["transform"] = "scale(2)"
        self.assertEqual(self.case()["kind"], "unsupported")

    def test_multiple_absolute_boxes_keep_individual_assignments(self):
        self.nodes.append(dict(self.nodes[2], line=4, attrs={"data-offset-y": "11"}))
        self.styles[2].update(position="absolute", left="1px")
        self.styles.append({"position": "absolute", "padding-top": "100%", "top": "2px"})
        case = self.case()
        host, first, second = protocol.flatten(case["children"])
        self.assertEqual(host["child_count"], 2)
        self.assertEqual(first["left"], 1)
        self.assertEqual(second["top"], 2)
        self.assertEqual(second["declarations"].strip(";"), "padding-top:100%")
        self.assertEqual([c["index"] for c in case["checks"]], [2, 3])

    def test_stray_end_tag_does_not_close_a_real_box(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "test.html"
            path.write_text("<body><div></div></div><div></div>")
            fixture = fixtures.Fixture(path, path.parent)
            self.assertEqual([n["parent"] for n in fixture.nodes], [-1, -1])
            path.write_text("<body><div><span></div>")
            with self.assertRaisesRegex(ValueError, "implicit HTML"):
                fixtures.Fixture(path, path.parent)


if __name__ == "__main__":
    unittest.main()
