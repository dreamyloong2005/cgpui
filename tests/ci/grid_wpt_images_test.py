"""Keep local assets scoped to the pinned tree, never to DOM fetches."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch
from types import SimpleNamespace

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import images


class AssetTest(unittest.TestCase):
    grid = ROOT / "css/css-grid"
    source = SimpleNamespace(grid=grid, path=grid / "items/case.html")
    asset = {"image_width": 9, "image_height": 7, "image_r": 1, "image_g": 2, "image_b": 3}

    def test_reject_external_before_access(self):
        with patch.object(images, "_read") as read:
            for url in ("file:///x.png", "/images/pic.png", "//example.org/x.png", "../x.svg",
                        "https://example.org/a.png", "../../support/x.png?v=2", "data:image/png,..."):
                with self.subTest(url=url), self.assertRaises(ValueError):
                    images.load(self.source, url)
            read.assert_not_called()

    def test_replacement_asset_is_intrinsic_input(self):
        with patch.object(images, "_read", return_value=self.asset) as read:
            css, table = images.replace(self.source, "div{content:url('../../support/image.png')}")
            read.assert_called_once_with(ROOT, "css/support/image.png")
        self.assertNotIn("support", css)
        marker, = table
        node = {"text": "", "tag": "div"}
        style = {"content": marker}
        images.attach({"nodes": [node], "images": table}, [style])
        self.assertNotIn("content", style)
        self.assertEqual(images.reference(node, style), [[0, 0, 9, 7, 1, 2, 3]])
        with self.assertRaises(ValueError):
            images.attach({"nodes": [node], "images": table}, [{"content": marker}])

    def test_only_pinned_shared_image_is_accepted(self):
        name = images.corpus.SHARED_PNG
        with patch.object(images, "_read", return_value=self.asset) as read:
            self.assertEqual(images.load(self.source, "/" + name), self.asset)
            for bad in ("/" + name + "?query", "https://example.org/" + name, "/" + name + ".png"):
                with self.assertRaisesRegex(ValueError, "outside verified"):
                    images.load(self.source, bad)
            read.assert_called_once_with(ROOT, name)

    def test_unscaled_solid_background_comes_from_its_own_verified_png(self):
        with patch.object(images, "_read", return_value=self.asset) as read:
            css, table = images.replace(self.source, "div{background-image:url('../../support/image.png')}")
            read.assert_called_once_with(ROOT, "css/support/image.png")
        marker, = table
        self.assertNotIn("support", css)
        nodes = [{"text": "", "tag": "div", "attrs": {}}]
        data = dict(css=css, nodes=nodes, images=table)
        style = {"background-image": marker, "width": "9px", "height": "7px"}
        copied = style.copy()
        images.attach(data, [copied])
        self.assertNotIn("background-image", copied)
        self.assertEqual(copied["background-color"], "rgb(1, 2, 3)")
        for bad in (dict(data, css=css+"div{background-repeat:no-repeat}"),
                    dict(data, images={marker: dict(self.asset, texels="fff")}),
                    dict(data, nodes=[dict(nodes[0], attrs={"style": "background-size:cover"})])):
            with self.assertRaises(ValueError):
                images.attach(bad, [style.copy()])
        with self.assertRaises(ValueError):
            images.attach(data, [style | {"width": "10px"}])

    def test_missing_color_is_not_assumed(self):
        with self.assertRaises(ValueError):
            images.reference({"image": {"image_width": 9, "image_height": 7}}, {})

    def test_missing_pinned_file_never_reaches_git(self):
        with patch.object(images.corpus, "git") as git:
            with self.assertRaisesRegex(ValueError, "missing pinned PNG"):
                images.load(self.source, "resources/missing.png")
        git.assert_not_called()


if __name__ == "__main__":
    unittest.main()
