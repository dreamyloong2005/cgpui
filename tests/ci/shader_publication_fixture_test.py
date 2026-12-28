"""Paired Shader package and receipt publication, without invoking Slang."""
from hashlib import sha256
import json
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/dev'))
import pack_effect as effect


class PublicationTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))
        self.source = ROOT / 'examples/component_lab/effects/progress.slang'
        self.output = self.root / 'progress.cgeffect'
        self.meta = self.root / 'progress.cgeffect.json'
        self.enterContext(patch.object(effect.shared, 'tool', return_value='slangc'))
        self.enterContext(patch.object(effect.shared, 'slangc_version', return_value='fixture'))
        self.stage = self.enterContext(patch.object(effect, 'compile_stage', return_value=b'A' * 32))

    def build(self):
        effect.build(self.source, self.output)
        data = self.output.read_bytes()
        receipt = self.meta.read_bytes()
        self.assertEqual(json.loads(receipt)['package_sha256'], sha256(data).hexdigest())
        self.assertEqual(set(self.root.iterdir()), {self.output, self.meta})
        return data, receipt

    def test_package_replace_failure_and_retry(self):
        old = self.build()
        self.stage.return_value = b'B' * 32
        replace = Path.replace

        def deny_package(path, target):
            if target == self.output:
                raise PermissionError('package held open')
            return replace(path, target)

        with patch.object(Path, 'replace', deny_package):
            with self.assertRaisesRegex(PermissionError, 'held open'):
                self.build()
            self.assertEqual((self.output.read_bytes(), self.meta.read_bytes()), old)
            self.meta.unlink()
            with self.assertRaisesRegex(PermissionError, 'held open'):
                self.build()
            self.assertEqual(self.output.read_bytes(), old[0])
            self.assertFalse(self.meta.exists())
        self.assertNotEqual(self.build(), old)

    def test_receipt_failure_keeps_package(self):
        self.output.write_bytes(b'last good')
        self.meta.mkdir()
        with self.assertRaises(OSError):
            self.build()
        self.assertEqual(self.output.read_bytes(), b'last good')
        self.assertTrue(self.meta.is_dir())
        self.assertEqual(set(self.root.iterdir()), {self.output, self.meta})

    def test_failed_rollback_preserves_recovery_and_blocks_next_writer(self):
        old = self.build()
        self.stage.return_value = b'B' * 32
        replace = Path.replace

        def deny_commit_and_rollback(path, target):
            if target == self.output or path.name == 'previous.json':
                raise PermissionError('file held open')
            return replace(path, target)

        with patch.object(Path, 'replace', deny_commit_and_rollback), self.assertRaisesRegex(OSError, 'rollback'):
            self.build()
        with self.assertRaises(FileExistsError):
            self.build()
        previous = self.root / '.progress.cgeffect.publishing' / 'previous.json'
        self.assertEqual((self.output.read_bytes(), previous.read_bytes()), old)
        self.assertNotEqual(self.meta.read_bytes(), old[1])

    def test_rollback_does_not_remove_a_foreign_replacement(self):
        replace = Path.replace

        def replace_receipt(path, target):
            if target == self.output:
                other = self.root / 'other'
                other.write_bytes(b'unrelated')
                replace(other, self.meta)
                raise PermissionError('package held open')
            return replace(path, target)

        with patch.object(Path, 'replace', replace_receipt), self.assertRaisesRegex(OSError, 'rollback'):
            self.build()
        self.assertFalse(self.output.exists())
        self.assertEqual(self.meta.read_bytes(), b'unrelated')

    @unittest.skipUnless(os.name == 'nt', 'Windows sharing mode')
    def test_windows_reader_holds_old_package(self):
        old = self.build()
        self.stage.return_value = b'B' * 32
        with self.output.open('rb') as reader:
            with self.assertRaises(PermissionError):
                self.build()
            self.assertEqual((reader.read(), self.meta.read_bytes()), old)
        with self.meta.open('rb') as reader:
            with self.assertRaises(PermissionError):
                self.build()
            self.assertEqual((self.output.read_bytes(), reader.read()), old)
        self.assertNotEqual(self.build(), old)


if __name__ == '__main__':
    unittest.main()
