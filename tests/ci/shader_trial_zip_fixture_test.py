"""The B3 archive can restore stage references only from prior inline records."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

from trim_shader_package_fixture_test import fixture

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import shader_trial_zip as trial


class ShaderTrialZip(unittest.TestCase):
    def setUp(self):
        self.header, self.payloads, self.records = fixture(b'CGMP')
        self.original = self.header + b''.join(self.records)
        self.stages = list(enumerate(self.payloads))
        self.full = trial.encode(self.original, self.stages, [0] * 4)
        self.alias = trial.encode(self.original, self.stages, [1] * 4)

    def test_restore_without_originals(self):
        self.assertEqual(self.alias, b'TRY1' + bytes([4, 1, 1, 1, 1]) + self.header +
                         b''.join(record[:12] for record in self.records))
        shared = {}
        self.assertEqual(trial.restore(self.full, 1, shared), self.original)
        for number in (2, 3):
            self.assertEqual(trial.restore(self.alias, number, shared), self.original)
        self.assertEqual(len(shared), 4)

    def test_bad_reference(self):
        shared = {}
        trial.restore(self.full, 1, shared)
        for owner in (0, 2, 3, 255):
            bad = self.alias[:8] + bytes([owner]) + self.alias[9:]
            with self.subTest(owner=owner), self.assertRaises(ValueError):
                trial.restore(bad, 2, shared.copy())
        with self.assertRaises(ValueError):
            trial.restore(self.alias, 2, {})
        with self.assertRaises(ValueError):
            trial.restore(self.alias, 2, {**shared, (1, 1): b'wrong'})
        with self.assertRaises(ValueError):
            trial.restore(self.alias + b'extra', 2, shared)

    def test_unequal_roundtrip_fails(self):
        # A valid ZIP CRC is not proof that the experiment reproduced the program.
        programs = [('a.cgmesh', self.original, self.stages, [0] * 4)]
        with patch.object(trial, 'restore', return_value=self.original[:-1]), self.assertRaises(ValueError):
            trial.archive(programs, trial=True, reuse=True)


if __name__ == '__main__':
    unittest.main()
