"""Only a literal track mutation after a layout flush can drive this host."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import reftest_sources

PATH = ("grid-lanes/subgrid/grid-lanes-subgridded-to-grid-lanes/track-sizing/"
        "column-auto-placed-subgrid-standalone-rows-007.html")
PAGE = """<html class="reftest-wait"><style>
  .root {display: grid-lanes; grid-template-columns: 40px 70px;}
</style><div class="root"><div></div></div>
<script>
  requestAnimationFrame(() => {
    document.body.offsetHeight;
    document.querySelector(".root").style.gridTemplateColumns = "60px 50px";
    document.documentElement.classList.remove("reftest-wait");
  });
</script></html>"""


class LaneResize(unittest.TestCase):
    def read(self, source):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / PATH
            path.parent.mkdir(parents=True)
            path.write_text(source, encoding="utf-8")
            return reftest_sources.fixture_input(PATH, Path(folder), True)

    def test_retains_initial_columns_and_literal_replacement(self):
        result = self.read(PAGE)
        self.assertIn("40px 70px", result["css"])
        self.assertEqual(result["lane_update"], "grid-template-columns:60px 50px")

    def test_rejects_ambiguous_mutations(self):
        for original, replacement in [
                ("document.body.offsetHeight;", ""), ("</script>", "foo();</script>"),
                ("<div>", '<div class="root">'), ("40px 70px", "40px 70px !important"),
                ("60px 50px", "auto"), ("60px 50px", "60px;display:none"),
                ("</style>", ".reftest-wait div {height: 1px}</style>")]:
            with self.subTest(replacement=replacement), self.assertRaises(ValueError):
                self.read(PAGE.replace(original, replacement))
