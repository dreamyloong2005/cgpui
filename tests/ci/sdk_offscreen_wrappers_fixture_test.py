"""Exercise only the SDK option parsers. Never run Git, mcpp or a packager."""

from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import tomllib
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from sdk_offscreen_fixture_test import PACKER, ROOT, WINDOWS

CI = ROOT / "scripts/ci"
WIN = (CI / "windows-sdk-package.ps1").read_text("utf-8")
LINUX = (CI / "linux-sdk-package.sh").read_text("utf-8")


class OffscreenWrappers(unittest.TestCase):
    def test_single_workspace_build_includes_the_optional_archives(self):
        output = ROOT / "build" / "not-written"
        required = {"packages/" + part.replace("_", "-") for part in WINDOWS}
        required.add("examples/workbench")
        for script, command, runtime in (
                ("windows-package.ps1", "& $mcpp build --profile $profileName", "toolchain-coupled"),
                ("linux-package.sh", '"$MCPP" build --profile "$profile"', "host-coupled")):
            source = (CI / script).read_text("utf-8")
            lines = [line.strip().rstrip(")") for line in source.splitlines() if " build --profile " in line]
            self.assertEqual(len(lines), 1)
            self.assertTrue(lines[0].endswith(command), lines)
            with patch.object(PACKER, "write_text") as write, redirect_stdout(StringIO()):
                PACKER.write_workspace(ROOT, output, runtime)
            config = tomllib.loads(write.call_args.args[1])["workspace"]
            self.assertEqual(config["build"]["cxx_runtime"], runtime)
            paths = {(output / name).resolve().relative_to(ROOT).as_posix() for name in config["members"]}
            self.assertTrue(required <= paths)
            self.assertFalse(any(name.startswith("tests/") for name in paths))

    def test_both_clean_checks_precede_packaging(self):
        self.assertLess(WIN.index("check-clean --repo-root $worktree"), WIN.index("& $packageScript "))
        self.assertLess(LINUX.index('check-clean --repo-root "$repo_root"'),
                        LINUX.index('"$script_dir/linux-package.sh"'))
        self.assertIn("--executable example-workbench/example_workbench @componentArgs", WIN)
        self.assertIn('--executable example-workbench/example_workbench \\\n  ${tool_arg:', LINUX)

    @unittest.skipUnless(sys.platform in ("linux", "win32"), "Windows/Linux SDK wrappers only")
    def test_variant_and_finalize_options_match_and_reject_duplicates(self):
        # Only the option and path setup, strictly before check-clean or any writes.
        windows = sys.platform == "win32"
        root = Path(self.enterContext(TemporaryDirectory()))
        folder = root / "scripts/ci"
        folder.mkdir(parents=True)
        if windows:
            script = folder / "arguments.ps1"
            prefix, marker, _ = WIN.partition("# Tracked changes would not reach")
            self.assertTrue(marker)
            script.write_text(prefix + 'Write-Output $packageName\nWrite-Output $componentArgs\n')
            shell = shutil.which("pwsh") or "powershell.exe"
            cmd = [shell, "-NoProfile", "-NonInteractive", "-File", script, "-Mode", "Release"]
            stem = "cgpui-sdk-windows-x64-release"
        else:
            script = folder / "arguments.sh"
            prefix, marker, _ = LINUX.partition('python3 "$script_dir/sdk-package.py" check-clean')
            self.assertTrue(marker)
            options, = [line for line in LINUX.splitlines() if line.startswith("  ${tool_arg:")]
            script.write_text(prefix + """printf '%s\\n' "$package_name" """ + options + "\n")
            cmd = ["bash", script, "release"]
            stem = "cgpui-sdk-linux-x86_64-release"

        def run(flags):
            args = [("-With" + name.title()) if windows else "--with-" + name for name in flags]
            return subprocess.run([*cmd, *args], cwd=root, capture_output=True, text=True,
                                  errors="replace", timeout=20)

        for names in [[], ["content"], ["offscreen"], ["tools", "widgets", "content", "offscreen"]]:
            result = run(reversed(names))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout.splitlines(), [stem + "".join("-" + key for key in names),
                                                          *("--with-" + key for key in names)])
        for flags in (["offscreen", "tools", "offscreen"], ["unknown"]):
            self.assertNotEqual(run(flags).returncode, 0)
        self.assertFalse((root / "build").exists())


if __name__ == "__main__":
    unittest.main()
