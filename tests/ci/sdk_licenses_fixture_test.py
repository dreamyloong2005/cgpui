"""Verify SDK notice bytes and inventories with stand-in libraries, not a release."""

import hashlib
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from sdk_widgets_fixture_test import ROOT, SDK, STEMS, stage
from sdk_consumer_stage import ARCHIVE, relocate

NOTICE = "metadata/licenses/Unicode-3.0.txt"
SOURCE = "docs/licenses/Unicode-3.0.txt"


class SDKLicenses(unittest.TestCase):
    def test_unicode_notice_is_in_every_base_sdk_and_archive_inventory(self):
        data = (ROOT / SOURCE).read_bytes()
        self.assertTrue(data.startswith(b"UNICODE LICENSE V3"))
        entry = dict(path=NOTICE, size=len(data), sha256=hashlib.sha256(data).hexdigest())
        for platform in STEMS:
            with self.subTest(platform=platform), TemporaryDirectory() as tmp:
                root, manifest = stage(Path(tmp), platform, widgets=False)
                self.assertEqual((root / NOTICE).read_bytes(), data)
                if platform == "macos":
                    self.assertEqual(manifest["metadata"].count(NOTICE), 1)
                    for path in ("lunasvg/LICENSE", "plutovg/LICENSE", "plutovg/source/FTL.TXT"):
                        dest = "metadata/licenses/" + path
                        self.assertEqual(manifest["metadata"].count(dest), 1)
                        self.assertEqual((root / dest).read_bytes(), (ROOT / "third_party" / path).read_bytes())
                else:
                    self.assertEqual([f for f in manifest["files"] if f["path"] == NOTICE], [entry])
                path = ARCHIVE.write_content_manifest(root, "fixture", platform, "fixture",
                                                      ARCHIVE.DEFAULT_SOURCE_DATE_EPOCH, "release")
                files = json.loads(path.read_bytes())["files"]
                self.assertEqual([f for f in files if f["path"] == NOTICE], [dict(entry, mode="0644")])
                installed, _ = relocate(root, Path(tmp), platform == "windows")
                self.assertEqual((installed / NOTICE).read_bytes(), data)

    def test_missing_or_empty_notice_stops_staging(self):
        with TemporaryDirectory() as tmp:
            repo = Path(tmp)
            source = repo / SOURCE
            for empty in (False, True):
                if empty:
                    source.parent.mkdir(parents=True)
                    source.touch()
                with self.subTest(empty=empty), self.assertRaisesRegex(SystemExit, "Unicode-3.0.txt"):
                    SDK.copy_sdk_licenses(repo, repo / "package", "linux")
                self.assertFalse((repo / "package" / NOTICE).exists())

    def test_refuses_redirected_license_directory(self):
        with TemporaryDirectory() as tmp:
            root, outside = Path(tmp) / "SDK", Path(tmp) / "outside"
            (root / "metadata").mkdir(parents=True)
            outside.mkdir()
            try:
                (root / "metadata/licenses").symlink_to(outside, target_is_directory=True)
            except OSError as error:
                self.skipTest(f"symlink creation unavailable: {error}")
            with self.assertRaisesRegex(SystemExit, "symlink"):
                SDK.copy_sdk_licenses(ROOT, root, "windows")
            self.assertFalse(list(outside.iterdir()))


if __name__ == "__main__":
    unittest.main()
