"""The native relayout must append after all children, not after the selector."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support.square_mutations import snapshots

SCRIPT = """document.body.offsetTop; let item = document.querySelector(".item");
let cloned = item.cloneNode(true); let parent = item.parentElement;
parent.appendChild(cloned); document.documentElement.classList.remove("reftest-wait");"""


class CloneTests(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(tag="div", parent=p, offsets=[], text="", attrs={})
                      for p in (-1, 0, 0, -1, 3)]
        self.nodes[0].update(text="  ", offsets=[0, 1])
        self.nodes[1]["attrs"]["class"] = "first item"
        self.nodes[3]["offsets"] = [0]

    def test_append_preserves_offsets_and_original(self):
        del self.nodes[1]["offsets"]  # The fixture parser omits this key on leaves.
        original = deepcopy(self.nodes)
        before, after = snapshots(SCRIPT, self.nodes, True)
        self.assertEqual(before, original)
        self.assertEqual(after[0]["offsets"], [0, 1, 2])
        self.assertEqual(after[3], original[1])
        self.assertEqual(after[5]["parent"], 4)
        after[3]["attrs"].clear()
        self.assertEqual(after[1], original[1])
        self.assertEqual(self.nodes, original)

    def test_reject_incomplete_or_ambiguous_clone(self):
        for script in (SCRIPT + "go();", SCRIPT.replace("true", "false"),
                       SCRIPT.replace(".item", "div"), SCRIPT.replace("reftest-wait", "pending"),
                       SCRIPT.replace("document.body.offsetTop;", "")):
            with self.assertRaises(ValueError):
                snapshots(script, self.nodes, True)
        self.nodes[1]["attrs"]["id"] = "duplicate"
        with self.assertRaises(ValueError):
            snapshots(SCRIPT, self.nodes, True)
