"""Pinned cross-suite resources: no implicit fetches, path guesses or painted substitutes."""
from hashlib import sha1, sha256
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import corpus, external_assets, images, reftest

REPO = corpus.CACHE / "upstream"
GRID = REPO / corpus.GRID
DICE, = external_assets.IMAGES


class ExternalAssetTest(unittest.TestCase):
    def test_exact_dependencies_only(self):
        self.assertEqual(len(external_assets.REFERENCES), 15)
        for path, digest in external_assets.ALL.items():
            self.assertEqual(corpus.PATHS.count(path), 1)
            self.assertRegex(digest, r"^[0-9a-f]{64}$")
        self.assertNotIn("css/css-sizing", corpus.PATHS)
        self.assertNotIn("quirks", corpus.PATHS)
        self.assertNotIn(DICE, corpus.REFERENCES)
        self.assertIn("../reference/blank.html", reftest.EXTERNAL)
        self.assertNotIn("../reference/other.html", reftest.EXTERNAL)
        self.assertNotIn("../css-sizing/contain-intrinsic-size/contain-intrinsic-size-009-ref.html",
                         reftest.EXTERNAL)

    def test_shared_png_resolution_is_restricted(self):
        fixture = SimpleNamespace(grid=GRID, path=GRID / "grid-lanes/intrinsic-sizing/case.html")
        relative = "../../../css-sizing/contain-intrinsic-size/resources/dice.png"
        with patch.object(images, "_read") as read:
            images.load(fixture, relative)
            read.assert_called_once_with(REPO, DICE)
            read.reset_mock()
            for url in (relative+"?new", relative+"#abc", relative.replace("dice", "Dice"),
                        relative.replace("dice", "other"), "https://wpt.invalid/"+DICE):
                with self.subTest(url=url), self.assertRaisesRegex(ValueError, "outside verified"):
                    images.load(fixture, url)
            read.assert_not_called()
        with tempfile.TemporaryDirectory() as tmp, patch.object(corpus, "git") as git:
            grid = Path(tmp) / corpus.GRID
            wrong = grid / "grid-lanes/track-sizing/auto-repeat/case.html"
            actual = grid / "grid-lanes/resources/pink-image.png"
            actual.parent.mkdir(parents=True)
            actual.write_bytes(b"different source path")
            with self.assertRaisesRegex(ValueError, "missing pinned PNG"):
                images.load(SimpleNamespace(grid=grid, path=wrong), "resources/pink-image.png")
            git.assert_not_called()

    def test_only_add_absent_verified_objects_to_the_default_cache(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder / ".git").mkdir()
            data = b"trusted bytes"
            digest = sha256(data).hexdigest()
            target = folder / DICE
            with patch.object(corpus, "git", return_value=data) as git:
                with self.assertRaisesRegex(ValueError, "untrusted"):
                    corpus._cache_asset(folder, DICE, "0"*64)
                self.assertFalse(target.exists())
                corpus._cache_asset(folder, DICE, digest)
                git.assert_called_with(folder, "--no-replace-objects", "cat-file", "blob", f"{corpus.REV}:{DICE}")
                self.assertEqual(target.read_bytes(), data)
                target.write_bytes(b"existing")
                git.reset_mock()
                corpus._cache_asset(folder, DICE, digest)
                self.assertEqual(target.read_bytes(), b"existing")
                with self.assertRaisesRegex(ValueError, "cache path"):
                    corpus._cache_asset(folder, "../outside", digest)
                git.assert_not_called()
            with patch.object(corpus, "_cache_asset") as add, patch.object(corpus, "verify") as verify:
                corpus.checkout(folder)
                verify.assert_called_once_with(folder.resolve())
                add.assert_not_called()

    def test_external_verifier_checks_git_and_manifest(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder / ".git").mkdir()
            path = folder / DICE
            path.parent.mkdir(parents=True)
            data = b"wrong image"
            path.write_bytes(data)
            digest = sha1(b"blob %d\0" % len(data) + data).hexdigest()
            entry = f"100644 blob {digest}\t{DICE}\0".encode()
            with patch.object(corpus, "git", side_effect=[corpus.TREE.encode(), entry]):
                with self.assertRaisesRegex(ValueError, "untrusted"):
                    corpus.verify(folder)
            with patch.object(corpus, "git", side_effect=[corpus.TREE.encode(), b""]):
                with self.assertRaisesRegex(ValueError, "missing pinned external"):
                    corpus.verify(folder)

    @unittest.skipUnless((REPO / DICE).is_file(), "requires upgraded Grid WPT cache")
    def test_real_cache_cross_suite_image(self):
        for path, digest in external_assets.ALL.items():
            self.assertEqual(sha256((REPO / path).read_bytes()).hexdigest(), digest)
        fixture = SimpleNamespace(grid=GRID, path=GRID / "../css-sizing/contain-intrinsic-size/ref.html")
        asset = images.load(fixture, "resources/dice.png")
        self.assertEqual((asset["image_width"], asset["image_height"]), (320, 240))
        self.assertNotIn("image_r", asset)
        self.assertEqual(asset["asset_sha256"], external_assets.IMAGES[DICE])


if __name__ == "__main__":
    unittest.main()
