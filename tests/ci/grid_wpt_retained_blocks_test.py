"""Check native reflow inputs, including edits discarded by computed style."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import model_blocks, retained_blocks as rb


class RetainedBlocksTest(unittest.TestCase):
    def test_keep_chain_and_flush_type(self):
        nodes = [dict(parent=i-1, tag="div", line=i+1, text="") for i in range(4)]
        css = [{"display": "grid", "height": "57px"}, {}, {}, {"display": "none", "height": "65px"}]
        script = 'offsetHeight; grid.style.paddingBottom = "8px"; offsetHeight; initiallyHidden.style.display = "block"'
        row = rb._program(nodes, css, script, None, 0)
        self.assertEqual(row["context"], dict(height=57, next_padding=8))
        self.assertEqual(row["children"], [{}, {}, dict(height=65)])
        with self.assertRaises(ValueError):
            rb._program(nodes, css, script.replace("offsetHeight;", "", 1), None, 0)
        nodes[-1]["parent"] = 0
        with self.assertRaises(ValueError):
            rb._program(nodes, css, script, None, 0)

    def test_do_not_strip_text_before_split(self):
        nodes = [dict(parent=-1, tag="div", line=1, text="\ntext\n")]
        css = [{"display": "grid", "width": "25px"}]
        inserted = {"background-color": "rgb(0, 128, 0)"}
        row = rb._program(nodes, css, "x.splitText(1)", inserted, 0)
        self.assertEqual(row["to"][:row["context"]["split"]], "\n")
        self.assertEqual(row["children"][0]["fill_g"], 128)
        with self.assertRaises(ValueError):
            rb._program(nodes, css, "x.splitText(90)", inserted, 0)

    def test_margin_is_not_normalized_to_the_reference(self):
        fixture = dict(css="#item { margin-top: calc(35% - 0px); }", nodes=[dict(attrs={"id": "item"})])
        styles = [{"margin-top": "35%"}]
        model_blocks.authored_margin(fixture, styles)
        self.assertEqual(styles[0]["margin-top"], "calc(35% - 0px)")
        with self.assertRaises(ValueError):
            model_blocks.authored_margin(fixture, [{"margin-top": "40%"}])
        with self.assertRaises(ValueError):
            model_blocks.authored_margin(fixture | dict(css=fixture["css"] * 2), [{"margin-top": "35%"}])


if __name__ == "__main__":
    unittest.main()
