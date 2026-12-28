"""H2 timed-save publications: real watcher and packer, no Slang, native child or GPU."""
from contextlib import redirect_stderr
from io import StringIO
from itertools import count
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from live_effect_edits import RED, edit, prepare, theme
from live_effect_package import package_evidence
from live_effect_package_fixture_test import compile_only
from live_effect_rejection_fixture_test import fake_stage
from live_effect_syntax import SyntaxRejection
import pack_effect
import watch_effect


def colored_stage(folder, compiler, target, stage):
    data = fake_stage(folder, compiler, target, stage)
    if stage == 'fragment' and (folder / 'app/color.slang').read_text(encoding='utf8') == RED:
        return data + b'// red \n'  # Distinguish the two synthetic MSL programs.
    return data


class TimedSaves(unittest.TestCase):
    def setUp(self):
        self.enterContext(redirect_stderr(StringIO()))
        self.enterContext(patch.object(pack_effect.shared, 'tool', return_value='fixture'))
        self.enterContext(patch.object(pack_effect.shared, 'slangc_version', return_value='2026.1-fixture'))
        self.enterContext(patch.object(pack_effect.shared, 'compile_one', side_effect=AssertionError))
        self.compiler = self.enterContext(patch.object(pack_effect, 'compile_target', side_effect=colored_stage))
        self.enterContext(patch.object(watch_effect, 'time', SimpleNamespace(monotonic=count().__next__)))
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.watch = watch_effect.EffectWatch(prepare(self.root), self.root / 'progress.live.json',
                                              self.root, target='metal')
        self.syntax = SyntaxRejection()
        for step in range(1, 6):
            self.settle()
            self.syntax.advance(self.watch, self.root, step)
            edit(self.root, step)

    def settle(self):
        self.watch.poll()
        self.watch.poll()
        self.assertTrue(self.watch.ready)

    def test_matching_red_and_repaired_publications(self):
        for step, baseline in [(2, self.syntax.prior), (4, self.syntax.recovered)]:
            edit(self.root, step)
            self.settle()
            self.assertEqual(self.syntax.verify_save(self.watch, self.root), baseline['package_sha256'])

    def test_stale_program_with_a_matching_receipt(self):
        self.compiler.side_effect = compile_only  # r6 includes red, but still generates green.
        edit(self.root, 2)
        self.settle()
        actual = package_evidence(self.root, 'metal')
        self.assertEqual(actual['dependencies'], self.syntax.prior['dependencies'])
        self.assertEqual(actual['package_sha256'], self.syntax.recovered['package_sha256'])
        with self.assertRaisesRegex(ValueError, 'at r6'):
            self.syntax.verify_save(self.watch, self.root)

    def test_config_drift_even_when_live_and_disk_agree(self):
        edit(self.root, 2)
        self.watch.live.write_bytes(theme(8))
        self.settle()
        self.assertEqual(package_evidence(self.root, 'metal'), dict(self.syntax.prior, revision=6))
        with self.assertRaisesRegex(ValueError, 'live config'):
            self.syntax.verify_save(self.watch, self.root)

    def test_live_receipt_revision_and_baselines(self):
        edit(self.root, 2)
        self.watch.poll()
        with self.assertRaisesRegex(ValueError, 'publication'):
            self.syntax.verify_save(self.watch, self.root)
        self.settle()
        for name in ('progress.cglive', 'progress.cgeffect', 'progress.cgeffect.json', 'color.slang'):
            path = self.root / name
            good = path.read_bytes()
            path.write_bytes(good + b'!')
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.syntax.verify_save(self.watch, self.root)
            path.write_bytes(good)
        with patch.object(self.watch, 'revision', 8), self.assertRaisesRegex(ValueError, 'at r8'):
            self.syntax.verify_save(self.watch, self.root)
        self.syntax.recovered['package_sha256'] = self.syntax.prior['package_sha256']
        with self.assertRaisesRegex(ValueError, 'distinct'):
            self.syntax.verify_save(self.watch, self.root)


if __name__ == '__main__':
    unittest.main()
