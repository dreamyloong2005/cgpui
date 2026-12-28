"""The mobile gate must not accept another target, stale APK or older launch."""
import copy
from pathlib import Path
import sys
import tempfile
import tomllib
import unittest
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import android_probe_checks as checks


class AndroidProbeTest(unittest.TestCase):
    def test_workspace_and_apk_agree_on_trial_floor(self):
        targets = tomllib.loads((ROOT / "mcpp.toml").read_text("utf-8"))["workspace"]["target"]
        gradle = (ROOT / "examples/mobile_demo/android/build.gradle").read_text("utf-8")
        for triple, abi in checks.ABIS.items():
            self.assertTrue(targets[triple]["toolchain"].startswith("android-ndk@"))
            self.assertIn(f"minSdk {targets[triple]['min_api_level']}", gradle)
            self.assertIn(f'"{abi}"', gradle)

    def test_artifact_is_from_this_build_and_target(self):
        triple = "aarch64-linux-android"
        target = dict(identity=triple, provider="android-ndk", fallback=False)
        artifact = dict(kind="shared", name="cgpui_mobile_probe", path=checks.LIBRARY)
        data = dict(status="ok", configuration=dict(target=target), artifacts=[artifact])
        self.assertEqual(checks.library_path(data, triple), Path(checks.LIBRARY))
        for wrong in (dict(identity="x86_64-linux-android"), dict(fallback=True),
                      dict(provider="llvm")):
            other = copy.deepcopy(data)
            other["configuration"]["target"].update(wrong)
            with self.assertRaises(ValueError):
                checks.library_path(other, triple)
        for artifacts in ([], [artifact, artifact], [dict(artifact, kind="static")]):
            with self.assertRaises(ValueError):
                checks.library_path(dict(data, artifacts=artifacts), triple)

    def test_elf_checks_all_segments_and_runtime(self):
        elf = """Machine: AArch64
  LOAD   0x000000 0x000000 R E 0x4000
  LOAD   0x000400 0x004400 RW  0x4000
  0x01 (NEEDED) Shared library: [libc.so]
  112: 0000 FUNC GLOBAL DEFAULT 13 Java_org_cgpui_probe_ProbeActivity_runProbe"""
        checks.check_elf(elf, "arm64-v8a")
        for bad in (elf.replace("RW  0x4000", "RW  0x1000"), elf.replace("LOAD", "NOTE"),
                    elf.replace("AArch64", "ARM"), elf.replace("libc.so", "libc++_shared.so"),
                    elf.replace("runProbe", "wrong"), elf.replace("13 Java", "UND Java")):
            with self.assertRaises(ValueError):
                checks.check_elf(bad, "arm64-v8a")

    def test_apk_matches_installed_libraries_byte_for_byte(self):
        with tempfile.TemporaryDirectory() as tmp:
            apk = Path(tmp) / "test.apk"
            libs = {abi: abi.encode() for abi in checks.ABIS.values()}
            with ZipFile(apk, "w") as package:
                for abi, content in libs.items():
                    package.writestr(f"lib/{abi}/{checks.LIBRARY}", content)
            checks.check_apk(apk, libs)
            with self.assertRaises(ValueError):
                checks.check_apk(apk, dict(libs, x86_64=b"stale"))

    def test_only_this_launch_can_pass(self):
        old = "run=111 status=0 api=35 arch=x86_64 page=4096"
        new = "run=222 status=0 api=35 arch=x86_64 page=16384"
        self.assertEqual(checks.launch_result(old + "\n" + new, 222), new)
        for log in (old, new.replace("status=0", "status=1"), new.replace("222", "2221"),
                    new + "\n" + new, "run=222 status=0 "):
            with self.assertRaises(ValueError):
                checks.launch_result(log, 222)


if __name__ == "__main__":
    unittest.main()
