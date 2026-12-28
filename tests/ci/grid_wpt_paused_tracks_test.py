import sys
from pathlib import Path
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import paused_tracks


class Keyframes(unittest.TestCase):
    HTML = """<html class="reftest-wait"><style>
       @keyframes anim {from {grid-template-rows: 10px 1fr;} to {grid-template-rows: 90px 1fr;}}
       .grid {display:grid;width:150px;animation: anim 12s -3s paused linear;}
       span {border:1px solid;}</style><body>
       <div class="grid"><span>first</span><span>second</span></div></body>
       <script>requestAnimationFrame(() => {
       document.documentElement.classList.remove('reftest-wait'); });</script></html>"""

    def source(self, html):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "animation" / "grid-template-rows-001.html"
            path.parent.mkdir()
            path.write_text(html)
            return paused_tracks.source(path, Path(tmp))

    def test_extract_both_endpoints_not_sampled_browser_value(self):
        result = self.source(self.HTML)
        self.assertEqual(result["track_animation"], ("grid-template-rows", "10px 1fr", "90px 1fr", .25))
        self.assertNotIn("@keyframes", result["css"])
        self.assertIn("grid-template-rows: 10px 1fr", result["css"])
        self.assertNotIn("90px", result["css"])

    def test_reject_other_timing_or_new_script(self):
        for before, after in (("paused", "running"), ("-3s", "-12s"), ("linear", "ease"),
                              ("});", "});more();"), ("to {grid-template-rows", "to {grid-template-columns")):
            with self.subTest(after=after), self.assertRaises(ValueError):
                self.source(self.HTML.replace(before, after))
