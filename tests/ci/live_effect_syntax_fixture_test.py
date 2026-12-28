"""H2 rollback at the compiler / watcher boundary; no executable or window is launched."""
from contextlib import redirect_stderr
from io import StringIO
import json
from pathlib import Path
from subprocess import CompletedProcess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from live_effect_edits import BROKEN, edit, prepare
from live_effect_syntax import SyntaxRejection
from live_effect_package_fixture_test import compile_only
import compile_shaders as tools
import pack_effect
import watch_effect


class SyntaxTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(redirect_stderr(StringIO()))
        self.enterContext(patch.object(tools, 'tool', return_value='fixture'))
        self.enterContext(patch.object(tools, 'slangc_version', return_value='2026.1-fixture'))
        self.compiler = self.enterContext(patch.object(tools.subprocess, 'run'))
        self.enterContext(patch.object(pack_effect, 'compile_target', side_effect=compile_only))
        self.enterContext(patch.object(pack_effect, 'compile_stage', side_effect=compile_only))
        self.message = 'app/color.slang(1): error 20002: syntax error.\n' + BROKEN + ' ' * 35 + '^\n'

    def settle(self):
        with patch.object(watch_effect.time, 'monotonic', side_effect=[0., .2]):
            self.watch.poll()
            self.watch.poll()

    def reject(self, code=1, message=None, target='dx12', stage=True):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.syntax = SyntaxRejection()
        self.watch = watch_effect.EffectWatch(prepare(self.root), self.root / 'progress.live.json',
                                               self.root, target=target)
        for step in (1, 2, 3):
            self.settle()
            self.syntax.advance(self.watch, self.root, step)
            edit(self.root, step)
        self.compiler.return_value = CompletedProcess([], code, '', message or self.message)
        with patch.object(watch_effect, 'build_snapshot') as build:
            if stage:
                build.side_effect = lambda *a, **kw: tools.compile_one(
                    'fixture', 'entry.slang', 'vertex_main', 'vertex', [], self.root / 'out')
            else:
                build.side_effect = lambda *a, **kw: tools.run(['validator'])
            self.settle()
        self.assertEqual(self.watch.revision, 4)

    def test_r4_records_abnormal_exit_separately_and_resets_on_recovery(self):
        for code, target in [(1, 'dx12'), (3221225477, None), (-11, 'vulkan'), (1, 'metal')]:
            self.reject(code, target=target)
            self.syntax.advance(self.watch, self.root, 4)
            with self.assertRaises(ValueError):
                self.syntax.finish(self.root)
            edit(self.root, 4)
            self.settle()
            self.syntax.advance(self.watch, self.root, 5)
            self.assertIsNone(self.watch.failed_compile_exit)
            self.syntax.finish(self.root)
            row = json.loads((self.root / 'syntax.json').read_bytes())
            self.assertEqual((row['compiler_exit'], row['abnormal_exit']), (code, code != 1))
            self.assertEqual(row['preserved']['target'], target or 'dual')
            self.assertEqual((row['line'], row['column']), (1, 36))

    def test_error_origin_message_and_coordinates(self):
        for change in [('color', 'wrapper'), ('(1)', '(2)'), (' ^', '^'), ('syntax error', 'internal error')]:
            self.reject(message=self.message.replace(*change))
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.syntax.advance(self.watch, self.root, 4)
        self.reject(stage=False)  # Even a validator emitting the same source location is not Slang.
        with self.assertRaises(ValueError):
            self.syntax.advance(self.watch, self.root, 4)

    def test_broken_publication_and_retained_files_must_agree(self):
        for name in ('progress.cglive', 'progress.cgeffect', 'progress.cgeffect.json', 'color.slang',
                     'progress.live.json', 'progress.slang'):
            self.reject()
            with (self.root / name).open('ab') as stream:
                stream.write(b'!')
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.syntax.advance(self.watch, self.root, 4)

    def test_rejection_needs_the_attempted_spacing_edit(self):
        self.reject()
        with patch.object(self.watch.pending, 'config', b'{}'), self.assertRaises(ValueError):
            self.syntax.advance(self.watch, self.root, 4)
        entry = b'// new entry\n' + self.watch.source.read_bytes()
        self.watch.source.write_bytes(entry)
        self.watch.pending.files[Path('progress.slang')] = entry
        with self.assertRaisesRegex(ValueError, 'Changed H2 entry'):
            self.syntax.advance(self.watch, self.root, 4)


if __name__ == '__main__':
    unittest.main()
