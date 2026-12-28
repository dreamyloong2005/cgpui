"""Synthetic executable evidence only: no compiler, process, device or server."""
from contextlib import redirect_stdout
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from media_macho_fixture_test import macho
from media_range_smoke_fixture_test import SUITES, artifact, report, smoke
from size_tools import media_range_imports as audit

CURL = '/usr/lib/libcurl.4.dylib'
PERFORM = '_curl_easy_perform'


class ImportTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.binary = artifact(self.root / 'example')

    def test_windows_compiler_and_transport(self):
        compiler = artifact(self.root / 'msvc/cl.exe')
        row = dict(arguments=[str(compiler)])
        with patch.object(audit.windows, 'inspect') as inspect:
            for invalid in ({}, row, dict(arguments=['cl.exe']), dict(arguments=[str(self.binary)])):
                with self.assertRaises(ValueError):
                    audit.inspect(self.binary, invalid, 'win32', True)
            inspect.assert_not_called()
            artifact(compiler.with_name('dumpbin.exe'))
            for libs in ([], ['KERNEL32.dll'], ['libcurl.dll'], ['Winhttp.dll', 'LIBCURL-X64.dll']):
                inspect.return_value = dict(direct_imports=libs)
                with self.assertRaises(ValueError):
                    audit.inspect(self.binary, row, 'win32', True)
            inspect.return_value = dict(direct_imports=['KERNEL32.dll', 'winhttp.dll'])
            self.assertEqual(audit.inspect(self.binary, row, 'win32', True)['bytes'], 7)
            inspect.assert_called_with(self.binary, compiler)
            with self.assertRaises(ValueError):
                audit.inspect(self.binary, row, 'win32', False)

    def test_only_one_linux_provider_in_needed(self):
        base = '0x1 (NEEDED) library: [libc.so.6]\n0x1d (RUNPATH) path: [libcurl.so.4]\n'
        curl = '0x1 (NEEDED) library: [libcurl.so.4]\n'
        with patch.object(audit, 'tool') as tool:
            tool.return_value = (base + curl).encode()
            self.assertEqual(audit.inspect(self.binary, {}, 'linux', True)['direct_imports'],
                             ['libc.so.6', 'libcurl.so.4'])
            tool.assert_called_once_with('readelf', '-Wd', self.binary)
            for text in (base, base + curl + curl, base + curl + curl.replace('.4', '.5'),
                         base + curl[:-2], base + curl.replace('libcurl.so.4', 'winhttp.dll')):
                tool.return_value = text.encode()
                with self.assertRaises(ValueError):
                    audit.inspect(self.binary, {}, 'linux', True)

    def test_macos_requires_import_from_curl(self):
        self.binary.write_bytes(macho([(PERFORM, 2)], [CURL]))
        self.assertIn(CURL, audit.inspect(self.binary, {}, 'darwin', True)['direct_imports'])
        for imports in ([], [(PERFORM, 1)], [(PERFORM, 2), ('_curl_easy_init', 1)]):
            self.binary.write_bytes(macho(imports, [CURL], tail=PERFORM.encode() + b'\0'))
            with self.assertRaises(ValueError):
                audit.inspect(self.binary, {}, 'darwin', True)

    def test_changed_during_inspection(self):
        def tool(*args):
            self.binary.write_bytes(b'changed')
            return b'0x1 (NEEDED) library: [libc.so.6]'
        with patch.object(audit, 'tool', side_effect=tool), self.assertRaisesRegex(ValueError, 'changed'):
            audit.inspect(self.binary, {}, 'linux', False)

    def test_offline_driver_measures_all_nine_without_loopback(self):
        self.measure(False)

    def test_optional_codec_requires_all_twelve_from_one_build(self):
        self.measure(True)

    def test_mixed_images_do_not_change_range_inventory(self):
        self.measure(True, images=True)

    def measure(self, mjpeg, images=False):
        files = {}
        root = self.root
        directory = root / 'target/aarch64-macos/0011223344556677'

        def run(args, env):
            if 'scripts/dev/media_fixture.py' in args:
                artifact(args[-1] / ('sync-mjpeg.avi' if '--mjpeg' in args else 'sync.avi'))
                return
            self.assertIn('-p', args)
            suite, rows = args[-1].split('/')[-1], []
            if suite == 'media_images':
                self.assertTrue(images)
                self.assertEqual(len(files), 12)
                return report(suite)  # No range compilation database for the joint consumer.
            package = 'tests-' + suite.replace('_', '-')
            for name in SUITES[suite]:
                source = artifact(root / 'tests' / suite / (name + '.cpp'))
                obj = artifact(directory / 'obj' / ('cgpui_' + package) / (name + '.o'))
                path = artifact(directory / 'bin' / package / name)
                path.write_bytes(macho([(PERFORM, 2)], [CURL]) if suite.startswith('media_http') else macho())
                files[name] = path
                rows.append(dict(file=str(source), directory=str(directory), output=str(obj)))
            Path(env['MCPP_COMPILE_COMMANDS']).write_text(json.dumps(rows), encoding='utf8')
            return report(suite)

        with patch.object(smoke, 'ROOT', root), patch.object(sys, 'platform', 'darwin'), \
                patch.object(smoke, 'run', side_effect=run), redirect_stdout(StringIO()) as capture:
            argv = ['--audit-imports'] + (['--mjpeg'] if mjpeg else [])
            self.assertEqual(smoke.main(argv + (['--images'] if images else [])), 0)
        data = json.loads(capture.getvalue())
        self.assertEqual(data['profile'], 'release')
        self.assertEqual(data['evidence'], 'direct-imports-only')
        self.assertEqual(len(data['programs']), 12 if mjpeg else 9)
        programs = {}
        for name, path in files.items():
            row = data['programs'][name]
            programs[path] = row
            self.assertEqual(row['sha256'], sha256(path.read_bytes()).hexdigest())
            self.assertEqual(CURL in row['direct_imports'], name.startswith('http_'))
        with self.assertRaises(ValueError):
            audit.report(programs, 'darwin', 'release', files, mjpeg=not mjpeg)
        removed = files['range_mjpeg_test' if mjpeg else 'range_wave_test']
        missing = {p: row for p, row in programs.items() if p != removed}
        other = artifact(root / 'other/bin/media' / removed.name)
        other.write_bytes(removed.read_bytes())
        for bad in (missing, missing | {other: programs[removed]}):
            with self.assertRaises(ValueError):
                audit.report(bad, 'darwin', 'release', files, mjpeg=mjpeg)
        removed.write_bytes(b'x' * removed.stat().st_size)
        with self.assertRaises(ValueError):
            audit.report(programs, 'darwin', 'release', files, mjpeg=mjpeg)
        removed.unlink()
        removed.hardlink_to(files['range_session_test'])
        with self.assertRaises(ValueError):
            audit.report(programs, 'darwin', 'release', files, mjpeg=mjpeg)


if __name__ == '__main__':
    unittest.main()
