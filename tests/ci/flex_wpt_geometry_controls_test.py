"""Input-only form and image snapshots; the measured CSS box comes from CGPUI."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support.geometry import _replay
from flex_wpt_support.geometry_boxes import native_box
from flex_wpt_support.geometry_source import FlexFixture
from flex_wpt_support.protocol import requests
from flex_wpt_geometry_mutations_test import read


class FlexControls(unittest.TestCase):
    def test_live_text_edit_preserves_html_sizing(self):
        snapshots = read("""<!doctype html><div id=t><input type=text id=i size=4 value=X
          data-expected-width=9876></div><script>test(function() { document.body.offsetTop;
          document.getElementById('i').value='YZ';checkLayout('#t'); });</script>""")
        styles = [dict(display="flex", selected=True),
                  {"font-family": "Arial", "font-size": "16px", "width": "calc(60% + 3px)"}]
        row, = _replay("editor", snapshots, [styles, styles])
        first = row["before"][0]["children"][0]
        last = row["boxes"][0]["children"][0]
        self.assertEqual(first["editor_char_0"], ord("X"))
        self.assertEqual([last[f"editor_char_{n}"] for n in range(2)], [ord("Y"), ord("Z")])
        self.assertEqual((last["editor_cols"], last["width_calc_percent"], last["width_calc_pixels"]), (4, 60, 3))
        self.assertNotIn("9876", requests(row)[0])

    def test_controls_are_typed_and_unknown_attributes_rejected(self):
        item = dict(tag="input", text="", attrs={"type": "range"})
        box = native_box(item, {"font-size": "15px", "writing-mode": "vertical-rl"}, {}, False)
        self.assertEqual((box["range_em"], box["form_vertical"]), (15, True))
        button = dict(tag="input", text="", attrs={"type": "submit", "value": "OK"})
        submit = native_box(button, {"font-size": "10px", "font-family": "Ahem"}, {}, False)
        self.assertTrue(submit["input_button"])
        self.assertEqual(submit["word_0"], 20)
        with self.assertRaisesRegex(ValueError, "unsupported form attributes"):
            read('<input type=text required><script>checkLayout("div")</script>')

    def test_loaded_image_uses_intrinsic_png_dimensions(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "support").mkdir()
            img = root / "support" / "sample.png"
            img.write_bytes(b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR" + struct.pack(">II", 71, 29))
            path = root / "test.html"
            body = """<div id=test><img id=pic onload="imageLoaded()" data-expected-width=9876></div>"""
            path.write_text(body + """<script>function changeImage(){
              document.getElementById("pic").src="support/sample.png"; }
              step_timeout(changeImage,0);function imageLoaded(){checkLayout('#test')}</script>""")
            first, last = FlexFixture(path, root).snapshots()
            self.assertEqual(first["nodes"][1]["image"], dict(pending_image=True))
            self.assertEqual(last["nodes"][1]["image"], dict(image_width=71, image_height=29))
            path.write_text(body + """<script>checkLayout('#test')</script>""")
            with self.assertRaisesRegex(ValueError, "image handler"):
                FlexFixture(path, root).snapshots()
