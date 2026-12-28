"""Runtime and private symbols are different ZIPs, even during local diagnostics."""
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
from size_tools import studio_msvc_bundle as bundle
from size_tools.studio_archive import archive, recover
from size_tools.studio_msvc_files import digest


class BundleTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.name = 'lab_dock'
        self.records = bundle.pack(self.root, self.name, b'executable', b'private symbols')
        self.folder = self.root / 'archives' / self.name
        self.primary = self.folder / 'runtime.zip'
        self.symbols = self.folder / 'symbols.zip'
        self.ids = [sha256(value).hexdigest() for value in (b'executable', b'private symbols')]

    def test_separate_files_restore_only_the_original_payloads(self):
        bundle.verify(self.root, self.name, self.records, *self.ids)
        with bundle.restored(self.root, self.name, self.records) as (exe, data, pdb):
            self.assertEqual(data, exe.read_bytes())
            self.assertEqual([digest(exe), digest(pdb)], self.ids)
            self.assertEqual(list(exe.parent.iterdir()), [exe])
            self.assertEqual(list(pdb.parent.iterdir()), [pdb])
        self.assertFalse(exe.exists() or pdb.exists())
        with self.assertRaises(FileExistsError):
            bundle.pack(self.root, self.name, b'other', b'other')
        bundle.verify(self.root, self.name, self.records, *self.ids)

    def test_reject_confused_payloads_and_modified_archive(self):
        with self.assertRaises(ValueError):
            bundle.verify(self.root, self.name, self.records, *reversed(self.ids))
        self.symbols.write_bytes(self.primary.read_bytes())
        with self.assertRaises(ValueError):
            bundle.verify(self.root, self.name, self.records, *self.ids)
        with self.assertRaises(ValueError), bundle.restored(self.root, self.name, self.records):
            self.fail('restored the wrong file')

    def test_even_a_fresh_zip_digest_cannot_authorize_extra_contents(self):
        with ZipFile(self.primary, 'a') as package:
            package.writestr('lab_dock.pdb', b'forbidden')
        item = dict(self.records['runtime'], zip_sha256=digest(self.primary), zip_bytes=self.primary.stat().st_size)
        with self.assertRaisesRegex(ValueError, 'ZIP contents'):
            recover(self.primary, item)

    def test_keep_archive_paths_fixed_and_symbols_nonexecutable(self):
        for name in ('../a', 'other', '/root', 'studio_crash_probe.exe'):
            with self.assertRaises(ValueError):
                bundle.pack(self.root, name, b'a', b'b')
        for name in ('../a', 'a/b', 'LPT1', 'a:b'):
            with self.assertRaises(ValueError):
                archive(self.root / 'unsafe.zip', name, 0o644, b'data')
        with self.assertRaisesRegex(ValueError, 'ZIP metadata'):
            recover(self.symbols, self.records['symbols'], mode=0o755)
