"""Isolation, ink identity and negative controls for labelled alignment frames."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, inventory, lanes_alignment_content as content
from grid_wpt_support import lanes_alignment_controls as controls, lanes_alignment_positioned as positioned
from grid_wpt_support import lanes_alignment_reverse as reverse, lanes_alignment_sizes as sizes
from grid_wpt_support import lanes_placement, lanes_position, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class AlignmentFrames(unittest.TestCase):
    def test_reject_degenerate_child_unmatched_or_missing_baseline(self):
        row = dict(kind="reftest", property="lane-position", nonempty_labels=True,
                   context=dict(inline_baseline=True), children=[{}],
                   reference_case=dict(kind="reftest", property="lane-position-grid"))
        body = "0 0 100 100 1 1 10 10"
        for a, b, status in (("10 "+body, "10 "+body, "passed"),
                             ("10 "+body, "10.0001 "+body, "failed"),
                             ("10 "+body, "10 "+body[:-2]+"0", "failed"),
                             ("nan "+body, "nan "+body, "failed"),
                             (body, body, "failed")):
            self.assertEqual(lanes_position.compare(row, a, [("ok", b)])["status"], status)

    def test_ch_requires_one_source_and_preserves_row_override(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"native.html"
            for override in ("grid: none", "all: unset", "grid-template-columns: 5px", "GRID-template: 5px"):
                path.write_text('<style>grid{grid-template-columns: 1ch auto;}</style>'
                                f'<grid style="{override}"></grid>', encoding="utf-8")
                with self.assertRaisesRegex(ValueError, "ambiguous"):
                    content.source(path, path.parent)
            path.write_text('<style>grid{grid-template-columns: 1ch auto;}</style>'
                            '<grid style="grid-template-rows: 5px"></grid>', encoding="utf-8")
            self.assertEqual(content.source(path, path.parent)["nodes"][0]["native_columns"], "1ch auto")

    def test_no_other_form_attributes(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"control.html"
            for field in ('type="password" value="start"', 'type="text" value="start" size="6"',
                          'type="text" value="end" onclick="x()"'):
                path.write_text(f"<input {field}>", encoding="utf-8")
                with self.assertRaisesRegex(ValueError, "control"):
                    controls.source(path, path.parent)
        with self.assertRaisesRegex(ValueError, "gradient"):
            controls._control(dict(tag="div", text=""), {"display": "inline-block", "width": "30px",
                              "height": "30px", "background-image": "none"}, "width", False)

    @unittest.skipUnless((GRID/sizes.GROUP).is_dir() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_alignment_cases(self):
        paths = sorted(p.relative_to(GRID).as_posix() for p in (GRID/sizes.GROUP).rglob("*.html"))
        files = inventory.inventory(GRID, paths)
        names = [n for n in paths if files[n]["type"] == "reftest" and lanes_placement.matches(n)]
        checks = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual(len(names), 29)
        self.assertEqual(sum(map(len, checks.values())), 142)
        for name, rows in checks.items():
            for row in rows:
                self.assertEqual(row["kind"], "reftest", name)
                self.assertEqual(row["context"]["grid_profile"], 1)
                if target := row.get("reference_case"):
                    self.assertNotEqual(protocol.request(0, row), protocol.request(0, target))
                if content.PATH.fullmatch(name) or positioned.PATH.fullmatch(name):
                    self.assertTrue(row["nonempty_labels"])
                if reverse.PATH.fullmatch(name):
                    self.assertTrue(row["reverse_labels"])
                    self.assertIn("fill-reverse", row["declarations"])
                if controls.PATH.fullmatch(name):
                    self.assertEqual(len(list(protocol.flatten(row["children"]))), 8)
        row = checks[sizes.GROUP+"grid-lanes-align-content-003.html"][9]
        self.assertTrue(row["context"]["inline_baseline"])
        self.assertIn("1ch auto", row["reference_case"]["declarations"])
        self.assertIn("29.25px", row["reference_case"]["declarations"])
        self.assertEqual(checks[sizes.STRETCH][0]["children"][0]["children"][0]["height_percent"], 50)


if __name__ == "__main__":
    unittest.main()
