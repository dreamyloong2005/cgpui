"""Unsigned Studio candidate inventory and isolated ZIPs, using host-independent ELF fixtures."""
from hashlib import sha256
import json
import os
from pathlib import Path
import stat
from struct import pack
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from zipfile import ZipFile, ZIP_DEFLATED
from zlib import crc32

from studio_elf_symbols_test import image

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_elf_bundle as bundle


class BundleTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.runtime = self.root / 'runtime'
        self.symbols = self.root / 'symbols'
        self.exe = self.runtime / 'lab_studio'
        self.debug = self.symbols / 'lab_studio.debug'
        self.pdfium = self.root / 'providers' / 'local-only.so'
        self.pdf = self.root / 'samples' / 'private-name.pdf'
        self.inputs = self.runtime, self.symbols, self.pdfium, self.pdf
        for path in (self.exe, self.debug, self.pdfium, self.pdf):
            path.parent.mkdir()
        debug = image(code=b'')
        name = b'lab_studio.debug\0'
        link = name + bytes(-len(name) % 4) + pack('<I', crc32(debug))
        self.debug.write_bytes(debug)
        self.debug.chmod(0o644)
        self.exe.write_bytes(image(symbols=False, link=link))
        self.exe.chmod(0o755)
        self.pdfium.write_bytes(b'\x7fELF\x02\x01\x01' + bytes(9) + b'\x03\x00\x3e\x00lib')
        self.pdf.write_bytes(b'%PDF-1.4\ndocument')

    def test_separate_costs_and_zip_roundtrip_exclude_external_resources(self):
        result = bundle.inventory(*self.inputs)
        self.assertEqual(result['mode'], 'inventory')
        for path, key, mode in [(self.exe, 'runtime', 0o755), (self.debug, 'symbols', 0o644)]:
            row = result[key]
            archive = self.root / f'{key}.zip'
            self.assertEqual(result[key + '_bytes'], path.stat().st_size)
            self.assertEqual(row, dict(file=path.name, bytes=path.stat().st_size,
                sha256=sha256(path.read_bytes()).hexdigest(), zip_file=archive.name,
                zip_bytes=archive.stat().st_size, zip_sha256=sha256(archive.read_bytes()).hexdigest()))
            with ZipFile(archive) as package:
                self.assertEqual(package.namelist(), [path.name])
                entry = package.getinfo(path.name)
                self.assertEqual(entry.date_time, (1980, 1, 1, 0, 0, 0))
                self.assertEqual(entry.external_attr >> 16, stat.S_IFREG | mode)
                self.assertEqual(entry.compress_type, ZIP_DEFLATED)
                self.assertEqual(package.read(entry), path.read_bytes())
        report = result['resources']
        self.assertEqual(report['mode'], 'inventory')
        self.assertEqual(report['totals']['bundled_bytes'], 0)
        self.assertNotIn(self.pdf.name, json.dumps(result))
        self.assertNotIn(self.pdfium.name, json.dumps(result))
        for path, item in zip((self.pdfium, self.pdf), report['resources'], strict=True):
            self.assertFalse(item['redistributable'])
            self.assertEqual(item['sha256'], sha256(path.read_bytes()).hexdigest())
            self.assertEqual(result[item['load'] + '_bytes'], path.stat().st_size)
        total = self.exe.stat().st_size + self.pdfium.stat().st_size
        self.assertEqual(result['with_provider_bytes'], total)
        self.assertEqual(result['with_fixture_bytes'], total + self.pdf.stat().st_size)

    def test_repeat_staging_at_different_paths_and_times_produces_identical_archives(self):
        before = bundle.inventory(*self.inputs)
        second = self.root / 'another'
        for original in (self.exe, self.debug):
            path = second / original.parent.name / original.name
            path.parent.mkdir(parents=True)
            path.write_bytes(original.read_bytes())
            path.chmod(0o755 if original == self.exe else 0o644)
            os.utime(path, (1000000000, 1000000000))
        after = bundle.inventory(second / 'runtime', second / 'symbols', self.pdfium, self.pdf)
        self.assertEqual(before, after)

    def reject(self):
        with self.assertRaises((ValueError, OSError)):
            bundle.inventory(*self.inputs)
        self.assertFalse(list(self.root.glob('*.zip')))

    def test_reject_unexpected_entries_and_aliases(self):
        for path in (self.runtime / 'probe', self.symbols / 'other.debug'):
            path.mkdir()
            self.reject()
            path.rmdir()
        (self.root / 'alias').hardlink_to(self.exe)
        self.reject()

    def test_reject_existing_archive_before_writing_either_file(self):
        symbols = self.root / 'symbols.zip'
        symbols.write_bytes(b'preserve')
        with self.assertRaises(FileExistsError):
            bundle.inventory(*self.inputs)
        self.assertFalse((self.root / 'runtime.zip').exists())
        self.assertEqual(symbols.read_bytes(), b'preserve')

    def test_reject_relative_paths_incorrect_headers_and_missing_fixture(self):
        with self.assertRaises(ValueError):
            bundle.inventory(self.runtime, self.symbols, self.pdfium, Path('relative.pdf'))
        with self.assertRaisesRegex(ValueError, 'shared library'):
            bundle.inventory(self.runtime, self.symbols, self.pdf, self.pdfium)
        self.pdf.write_bytes(b'not a PDF')
        self.reject()
        self.pdf.unlink()
        self.reject()

    def test_reject_linked_provider(self):
        alias = self.root / 'alias.so'
        alias.hardlink_to(self.pdfium)
        self.reject()

    def test_reject_ancestor_aliases(self):
        try:
            alias = self.root / 'shortcut'
            alias.symlink_to(self.pdf.parent, target_is_directory=True)
        except OSError:  # Unprivileged Windows environments cannot create directory links.
            alias = self.pdfium.parent / '..' / self.pdf.parent.name
        with self.assertRaisesRegex(ValueError, 'non-linked path'):
            bundle.inventory(self.runtime, self.symbols, self.pdfium, alias / self.pdf.name)

    def test_reject_mismatched_debug_file(self):
        self.debug.write_bytes(image(identity=b'bad!'))
        self.reject()

    def test_reject_unsafe_linux_mode_bits(self):
        # Windows does not expose POSIX executable modes. Exercise the same check via st_mode.
        with (patch.object(bundle, 'regular') as inspect, patch.object(os, 'name', 'posix')):
            inspect.return_value.st_mode = stat.S_IFREG | 0o4755
            with self.assertRaisesRegex(ValueError, 'mode'):
                bundle.staged(self.runtime, self.exe.name, 0o755)

    def test_written_zip_checked_against_original_not_just_its_crc(self):
        with patch.object(ZipFile, 'read', return_value=b'other'), self.assertRaisesRegex(ValueError, 'ZIP'):
            bundle.inventory(*self.inputs)


if __name__ == '__main__':
    unittest.main()
