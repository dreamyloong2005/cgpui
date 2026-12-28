"""Linux SDK metadata with simulated native package databases, on any host."""

from pathlib import Path
from subprocess import CompletedProcess
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/ci"))
import sdk_linux_packages as packages


class LinuxPackageVersions(unittest.TestCase):
    def setUp(self):
        self.which = self.enterContext(patch.object(packages.shutil, "which"))
        self.query = self.enterContext(patch.object(packages.subprocess, "run"))

    def test_arch_preserves_package_keys_and_ignores_stderr(self):
        self.which.return_value = "/usr/bin/pacman"

        def query(command, **kwargs):
            self.assertEqual(command[:-1], ["/usr/bin/pacman", "-Q"])
            self.assertTrue(kwargs["capture_output"])
            if command[-1] == "libxml2":
                return CompletedProcess(command, 1, "", "error: missing")
            return CompletedProcess(command, 0, f"{command[-1]} 1:2.3.4-1\n", "warning: test")

        self.query.side_effect = query
        names = ("harfbuzz", "freetype2", "fontconfig", "wayland", "libxkbcommon",
                 "dbus", "vulkan-icd-loader")
        self.assertEqual(packages.linux_package_versions(),
                         {**dict.fromkeys(names, "1:2.3.4-1"), "libxml2": "not installed"})
        self.which.assert_called_once_with("pacman")
        self.assertEqual(self.query.call_count, 8)

    def test_debian_amd64_development_packages_only(self):
        self.which.side_effect = {"dpkg-query": "/usr/bin/dpkg-query"}.get
        version = "2:1.3.4+dfsg-1~ubuntu2"

        def query(command, **kwargs):
            self.assertEqual(command[:-1], ["/usr/bin/dpkg-query", "-W",
                                           r"-f=${Package}\t${db:Status-Status}\t${Version}\n"])
            self.assertTrue(command[-1].endswith(":amd64"))
            name = command[-1].removesuffix(":amd64")
            if name == "libxml2-dev":
                return CompletedProcess(command, 1, "", "not found")
            status = "config-files" if name == "libdbus-1-dev" else "installed"
            return CompletedProcess(command, 0, f"{name}\t{status}\t{version}\n", "warning")

        self.query.side_effect = query
        names = ("libharfbuzz-dev", "libfreetype-dev", "libfontconfig-dev", "libwayland-dev",
                 "libxkbcommon-dev", "libvulkan-dev")
        self.assertEqual(packages.linux_package_versions(),
                         {**dict.fromkeys(names, version), "libdbus-1-dev": "not installed",
                          "libxml2-dev": "not installed"})
        self.assertEqual(self.query.call_count, 8)

    def test_legacy_fontconfig_only_when_installed(self):
        self.which.side_effect = {"dpkg-query": "dpkg-query"}.get
        missing = CompletedProcess([], 1, "", "package absent")
        for legacy in (True, False):
            row = CompletedProcess([], 0, "libfontconfig1-dev\tinstalled\t2.13.1-4\n", "")
            self.query.side_effect = [missing] * 3 + [row if legacy else missing] + [missing] * 5
            versions = packages.linux_package_versions()
            self.assertEqual(len(versions), 8)
            self.assertEqual(versions.get("libfontconfig1-dev"), "2.13.1-4" if legacy else None)
            self.assertEqual(versions.get("libfontconfig-dev"), None if legacy else "not installed")

    def test_reject_errors_and_malformed_output_without_recording_a_version(self):
        self.which.return_value = "pacman"
        for code, output in ((2, ""), (1, "harfbuzz 2.3"), (0, "wrong 2.3"),
                             (0, "harfbuzz error"), (0, "harfbuzz 2.3\nharfbuzz 3.1")):
            self.query.return_value = CompletedProcess([], code, output, "database error")
            with self.subTest(output=output), self.assertRaisesRegex(SystemExit, "harfbuzz"):
                packages.linux_package_versions()
        self.which.side_effect = {"dpkg-query": "dpkg-query"}.get
        self.query.return_value = CompletedProcess([], 0, "libharfbuzz-dev\tinstalled\terror\n", "")
        with self.assertRaisesRegex(SystemExit, "invalid version"):
            packages.linux_package_versions()

    def test_no_package_manager_fails_explicitly(self):
        self.which.return_value = None
        with self.assertRaisesRegex(SystemExit, "pacman or dpkg-query"):
            packages.linux_package_versions()
        self.query.assert_not_called()


if __name__ == "__main__":
    unittest.main()
