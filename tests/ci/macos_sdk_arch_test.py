"""Check macOS SDK variant selection and reject unsafe requests before any writes."""

from itertools import permutations
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
CI = ROOT / "scripts" / "ci"


class MacOSSDKArchTest(unittest.TestCase):
    def test_staging_and_release_output_selection(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            build = root / "build"
            build.mkdir()
            cmd = ["bash", "-euc", """
                source "$1"; shift
                cgpui_sdk_output "$@"
                printf "%s|%s|%s%s%s" "$output_root" "$variant" "$tool_arg" "$widget_arg" "$content_arg"
            """, "bash", CI / "macos-sdk-output.sh", root, "arm64"]
            default = build / "phase-j-release/macos-arm64"
            flags = ("--with-tools", "--with-widgets", "--with-content")
            for count in range(len(flags) + 1):
                for args in permutations(flags, count):
                    ordered = [flag for flag in flags if flag in args]
                    suffix = "".join(flag.removeprefix("--with") for flag in ordered)
                    expected = f"{default}{suffix}|{suffix}|{''.join(ordered)}"
                    with self.subTest(args=args):
                        self.assertEqual(subprocess.check_output([*cmd, *args], text=True), expected)
            self.assertEqual(subprocess.check_output([*cmd, "build/My SDK"], text=True),
                             f"{build}/My SDK||")
            self.assertEqual(subprocess.check_output([*cmd, build / "My SDK", "--with-content"], text=True),
                             f"{build}/My SDK-content|-content|--with-content")
            self.rejected("expected", *cmd, "--unknown")
            self.rejected("expected", *cmd, "--with-content", "build/My SDK")
            for flag in flags:
                self.rejected("expected", *cmd, flag, flag)
                self.rejected("duplicate SDK component flag", sys.executable, CI / "macos-sdk-consumer.py",
                              "missing.tar.gz", "arm64", flag, flag)
                (build / flag.replace("--with-", "alias-")).symlink_to(root, target_is_directory=True)
                self.rejected("symlink", *cmd, "build/alias", flag)
            for path in ("build", "not-build", "build/../wrong", root, root / "outside"):
                self.rejected("subdirectory", *cmd, path)
            self.assertFalse(default.parent.exists())

    def rejected(self, message, *args):
        result = subprocess.run(args, cwd=ROOT, capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(message, result.stderr)

    def test_intel_requests_do_not_touch_package(self):
        # Use a valid in-tree output, so path confinement cannot mask a missing
        # architecture check before macos-package.sh cleans the output root.
        build = ROOT / "build"
        build.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=build) as temp:
            root = Path(temp)
            manifest = {"platform": "macos", "mode": "release", "architecture": "x86_64",
                        "deployment_target": "26.0"}
            (root / "manifest.json").write_text(json.dumps(manifest))
            self.rejected("requires native macOS arm64", CI / "macos-package.sh",
                          "x86_64", "release", root)
            self.rejected("requires native macOS arm64", CI / "macos-phase-j-release.sh",
                          "x86_64", root)
            self.rejected("invalid choice", sys.executable, CI / "sdk-package.py",
                          "stage-macos", "--repo-root", ROOT, "--build-dir", root,
                          "--package-root", root, "--mode", "release", "--arch", "x86_64")
            name = "cgpui-macos-x86_64-release"
            archive = root / "artifacts" / (name + ".tar.gz")
            self.rejected("must target arm64", sys.executable, CI / "create-release-artifact.py",
                          "--platform", "macos", "--package-root", root, "--package-name", name,
                          "--archive-name", archive.name, "--output", archive)
            self.rejected("invalid choice", sys.executable, CI / "macos-sdk-consumer.py",
                          archive, "x86_64")
            self.assertEqual(list(root.iterdir()), [root / "manifest.json"])
            self.assertEqual(json.loads((root / "manifest.json").read_text()), manifest)


if __name__ == "__main__":
    unittest.main()
