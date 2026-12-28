"""H2 transcript fixtures: exercise real watchers, not a compiler, native renderer or GPU."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from itertools import count
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import live_effect_probe as probe
from live_effect_edits import edit, theme
from live_effect_package import package_evidence
from live_effect_package_fixture_test import compile_only, SLOTS
import pack_effect
import watch_effect

ACK = 'rejection revision=4 active=3 reason=missing-target'


def transcript(system='win32', ack=False):
    revisions = (1, 1, 2, 3, 3, 5)
    steps = [f'step {i} revision={r} frame={i+1} other_frame={i+1} system={system} '
             'pixels=ok attribution=ok trace=ok software=0 Fixture' for i, r in enumerate(revisions)]
    if ack:
        steps.insert(4, ACK)
    return steps + ['diff 7 1 5 2 800 480 0 ' + '0000ffff' * 64]


def fake_stage(folder, compiler, target, stage):
    if b'c + ;' in (folder / 'app/color.slang').read_bytes():
        raise pack_effect.shared.CompilationFailure(1, 'color.slang:1:36: error 20002: syntax error.')
    return compile_only(folder, compiler, target, stage)


class RejectionTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(redirect_stdout(StringIO()))
        self.enterContext(redirect_stderr(StringIO()))
        self.child = self.enterContext(patch.object(probe.subprocess, 'Popen'))
        self.child.return_value.wait.return_value = 0
        self.enterContext(patch.object(pack_effect.shared, 'tool', return_value='fixture'))
        self.enterContext(patch.object(pack_effect.shared, 'slangc_version', return_value='2026.1-fixture'))
        self.enterContext(patch.object(pack_effect.shared, 'compile_one', side_effect=AssertionError))
        self.compiler = self.enterContext(patch.object(pack_effect, 'compile_target', side_effect=fake_stage))
        self.enterContext(patch.object(pack_effect, 'compile_stage', side_effect=fake_stage))
        self.enterContext(patch.object(probe.threading, 'Thread',
                                       lambda *, target, daemon: SimpleNamespace(start=target)))

        self.enterContext(patch.object(watch_effect, 'time', SimpleNamespace(monotonic=count().__next__)))
        poll = watch_effect.EffectWatch.poll
        self.after_r4 = None
        def settle(watch):
            poll(watch)
            if not watch.ready:
                poll(watch)
            if self.after_r4 and watch.revision == 4:
                self.after_r4(watch)

        self.enterContext(patch.object(watch_effect.EffectWatch, 'poll', settle))

    def drive(self, lines, backend='dx12', system='win32', reject=True):
        work = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.report = work / 'report'
        self.report.mkdir()
        self.child.return_value.stdout = lines
        published = []
        publish = watch_effect.publish

        def observe(path, revision, config, package, error=''):
            publish(path, revision, config, package, error)
            self.assertEqual(revision, len(published) + 1)
            color = (work / 'color.slang').read_bytes()
            evidence = None
            if not error:
                target = {1: 'dx12', 2: 'vulkan', 3: 'metal'}[int.from_bytes(package[8:12], 'little')]
                evidence = package_evidence(work, target)
            published.append((color, json.loads(config), evidence))

        with patch.object(watch_effect, 'publish', observe):
            probe.run(Path('probe'), backend, work, self.report, system=system, target=backend, reject_target=reject)
        self.assertEqual(len(published), 5)
        return published

    def test_only_r4_is_the_other_target(self):
        for system, backend, wrong in [('win32', 'dx12', 'vulkan'), ('x11', 'vulkan', 'dx12'),
                                       ('cocoa', 'metal', 'vulkan')]:
            with self.subTest(system=system):
                published = self.drive(transcript(system, ack=True), backend, system)
                self.assertEqual(self.child.call_args.args[0][-1], '--reject-target')
                self.assertEqual([e['target'] for _, _, e in published], [backend] * 3 + [wrong, backend])
                red, rejected, recovered = published[2:]
                self.assertIn(b'float4(1,0,0,1)', red[0])
                self.assertEqual(red[0], rejected[0])
                self.assertNotEqual(recovered[0], red[0])
                self.assertEqual([p[1]['theme']['spacing']['demo.gap'] for p in published[2:]], [20, 8, 20])
                evidence = json.loads((self.report / 'rejection.json').read_bytes())
                self.assertEqual(evidence, rejected[2])
                self.assertEqual(evidence['revision'], 4)
                self.assertCountEqual(evidence['stages'], SLOTS[wrong])
                self.assertEqual(json.loads((self.report / 'report.json').read_bytes())['revision'], 5)

    def test_exactly_one_ack_between_steps_three_and_four(self):
        for index, extra in [(4, []), (3, [ACK]), (5, [ACK]), (4, [ACK, ACK]),
                             (4, [ACK.replace('=4', '=5')]), (4, [ACK.replace('=3', '=4')]),
                             (4, [ACK.replace('missing-target', 'syntax')]), (4, [ACK + ' extra'])]:
            lines = transcript()
            lines[index:index] = extra
            with self.subTest(index=index, extra=extra):
                with self.assertRaises(ValueError):
                    self.drive(lines)
                self.assertFalse((self.report / 'report.json').exists())
                self.assertFalse((self.report / 'rejection.json').exists())

    def test_ack_requires_a_successful_r4_publication(self):
        def stale(watch):
            body = watch.path.read_bytes()
            watch.path.write_bytes(body[:4] + (3).to_bytes(8, 'little') + body[12:])

        def fail_wrong_target(folder, compiler, target, stage):
            if target == 'spirv':
                raise ValueError('simulated compile failure')
            return fake_stage(folder, compiler, target, stage)

        for change_at, compiler in [(0, fake_stage), (1, fake_stage), (None, fail_wrong_target)]:
            calls = count()
            self.compiler.side_effect = compiler
            self.after_r4 = lambda w: stale(w) if next(calls) == change_at else None
            with self.subTest(change_at=change_at), self.assertRaises(ValueError):
                self.drive(transcript(ack=True))
            self.assertFalse(list(self.report.iterdir()))

    def test_wrong_target_requires_the_whole_edit(self):
        def drift(folder, step, reject):
            edit(folder, step, reject)
            if step == changed:
                (folder / name).write_bytes(content)
        for changed, name, content in [(2, 'progress.live.json', theme(8)), (2, 'color.slang', b'other'),
                                       (3, 'progress.live.json', theme(20)), (3, 'color.slang', b'other'),
                                       (3, 'progress.slang', b'#include "color.slang"\n// another entry'),
                                       (4, 'progress.live.json', theme(8)), (4, 'color.slang', b'other')]:
            with self.subTest(step=changed, name=name), patch.object(probe, 'edit', drift), self.assertRaises(ValueError):
                self.drive(transcript(ack=True))

    def test_syntax_error_mode_never_accepts_target_rejection(self):
        published = self.drive(transcript(), reject=False)
        self.assertNotIn('--reject-target', self.child.call_args.args[0])
        self.assertIsNone(published[3][2])
        self.assertEqual(published[4][2]['revision'], 5)
        self.assertFalse((self.report / 'rejection.json').exists())
        evidence = json.loads((self.report / 'syntax.json').read_bytes())
        self.assertEqual(evidence['preserved'], published[2][2])
        self.assertEqual(evidence['compiler_exit'], 1)
        self.assertFalse(evidence['abnormal_exit'])
        with self.assertRaises(ValueError):
            self.drive(transcript(ack=True), reject=False)
        self.assertFalse(list(self.report.iterdir()))

    def test_wrong_diagnostic_is_not_a_syntax_rollback(self):
        def fail(folder, *args):
            if b'c + ;' in (folder / 'app/color.slang').read_bytes():
                raise pack_effect.shared.CompilationFailure(19, 'wrapper.slang:20:6: catastrophic internal failure')
            return fake_stage(folder, *args)

        self.compiler.side_effect = fail
        with self.assertRaises(ValueError):
            self.drive(transcript(), reject=False)
        self.assertFalse((self.report / 'report.json').exists())

    def test_invalid_modes_fail_before_launch(self):
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        for target, measure in [(None, False), ('vulkan', False), ('dx12', True)]:
            with self.subTest(target=target, measure=measure), self.assertRaises(ValueError):
                probe.run(Path('probe'), 'dx12', root, root, measure, target=target, reject_target=True)
        self.child.assert_not_called()


if __name__ == '__main__':
    unittest.main()
