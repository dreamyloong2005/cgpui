"""Rebuilding a preview must never surrender the working child on a failed handoff."""
from hashlib import sha256
import os
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import preview_rebuild as rebuild
from preview_state_fixture_test import frame


class RebuildTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(sys, 'platform', 'linux'))
        self.enterContext(patch.dict(os.environ, CGPUI_EXIT_AFTER_FIRST_FRAME='1', CGPUI_RENDERER='dx12',
                                     CGPUI_LINUX_BACKEND='wayland', CGPUI_PREVIEW_CAPTURE='1'))
        self.dirs, self.children, self.clients, self.seeds = [], [], [], []
        self.actions = []
        self.fault = None
        self.enterContext(patch.object(rebuild, 'stage', self.build))
        self.enterContext(patch.object(rebuild, 'Child', self.launch))
        self.enterContext(patch.object(rebuild, 'Client', self.connect))

    def build(self, tmp, jobs):
        self.assertEqual(jobs, 2)
        self.assertTrue(tmp.is_dir())
        self.assertNotIn(tmp, self.dirs)
        self.dirs.append(tmp)
        if self.fault == 'build':
            raise SystemExit('failed to compile')
        exe = tmp / 'lab_preview'
        payload = f'build {len(self.dirs)}'.encode()
        exe.write_bytes(payload)
        return exe, dict(sha256=sha256(payload).hexdigest(), triple='x86_64-pc-linux-gnu', mcpp='test')

    def launch(self, command, *, cwd, env, capture=False):
        self.assertFalse(capture)
        self.assertEqual(cwd, self.dirs[-1])
        self.assertEqual(command, [cwd / 'lab_preview', '--restore' if self.children else '--rebuild'])
        self.assertEqual({k: v for k, v in env.items() if k.startswith('CGPUI_')},
                         {'CGPUI_LINUX_BACKEND': 'x11', 'CGPUI_RENDERER': 'vulkan'})
        child = MagicMock(pid=100 if self.fault == 'same_pid' else 100 + len(self.children))
        child.__enter__.return_value = child
        self.children.append(child)
        return child

    def connect(self, child, system, backend, capture=False, *, seed=None):
        self.assertEqual((system, backend, capture), ('x11', 'vulkan', False))
        self.assertIs(child, self.children[-1])
        self.seeds.append(seed)
        if self.fault == 'timeout':
            raise TimeoutError('candidate first frame timed out')
        device = ('41', '1' if self.fault == 'device' else '0')

        def call(op, alias='a', argument=''):
            if op == 'handoff':
                self.actions.append(argument)
                stale = ((argument == 'hold' and self.fault == 'late') or
                         (argument.startswith('mark ') and self.fault == 'stale'))
                failed = argument == 'activate' and self.fault == 'activation'
                return SimpleNamespace(status='stale' if stale or failed else 'ok')
            self.assertEqual(op, 'tree')
            self.assertIn(alias, ('a', 'b'))
            fields = frame() if alias == 'a' else frame('25', '0')
            if alias == 'b':
                if self.fault == 'unavailable':
                    return SimpleNamespace(fields=fields, status='stale')
                if self.fault == 'stopped' and child is not self.children[0]:
                    child.pid = None
                if self.fault == 'wrong' and child is not self.children[0]:
                    fields['focused'] = '1'
            return SimpleNamespace(fields=fields, status='ok')

        client = SimpleNamespace(device=device, call=call, schema=int(seed[1]) if seed else 1)
        self.clients.append(client)
        return client

    def assert_clean(self):
        for directory in self.dirs:
            self.assertFalse(directory.exists())
        for child in self.children:
            child.__exit__.assert_called_once()

    def test_restart_then_upgrade_uses_new_images_and_disposes_only_retired_sessions(self):
        with rebuild.Supervisor('x11', 'vulkan', jobs=2) as run:
            self.assertEqual(run.pid, 100)
            for version in (1, 2):
                run.rebuild(version)
                self.assertEqual(run.pid, 100 + version)
                self.assertIs(run.client, self.clients[-1])
                self.assertEqual(run.build['image_bytes'], len(b'build 1'))
                self.assertEqual(list(run.build['timing_ns']), [
                    'build_stage', 'export', 'migration', 'checkpoint', 'launch_to_ready',
                    'verify', 'handoff', 'retire', 'total'])
                self.children[-2].finish.assert_called_once()
                self.children[-1].finish.assert_not_called()
                self.assertFalse(self.dirs[-2].exists())
                self.assertTrue(self.dirs[-1].is_dir())
        self.assertEqual(self.seeds, [None, 'v1 75 demo/slider 25 -', 'v2 0.75 demo/slider 0.25 -'])
        self.children[-1].finish.assert_called_once()
        self.assert_clean()

    def rollback(self, fault, error, launches):
        with rebuild.Supervisor('x11', 'vulkan') as run:
            active = run.client
            self.fault = fault
            with self.assertRaises(error):
                run.rebuild(2)
            self.assertEqual(run.pid, 100)
            self.assertIs(run.client, active)
            self.assertEqual(len(self.children), launches)
            self.children[0].finish.assert_not_called()
            self.children[0].__exit__.assert_not_called()
            self.assertTrue(self.dirs[0].is_dir())
            self.assertTrue(all(not path.exists() for path in self.dirs[1:]))
            if launches > 1:
                self.children[-1].__exit__.assert_called_once()
            self.fault = None
            self.assertEqual(run.client.call('tree', 'a').fields['percent'], '75')
        self.children[0].finish.assert_called_once()
        self.assert_clean()

    def test_build_failure(self):
        self.rollback('build', RuntimeError, 1)

    def test_migration_failure(self):
        with patch.object(rebuild, 'migrate', side_effect=ValueError('unsupported schema')):
            self.rollback('migration', ValueError, 1)

    def test_candidate_timeout(self):
        self.rollback('timeout', TimeoutError, 2)

    def test_candidate_adapter_mismatch(self):
        self.rollback('device', (ValueError, RuntimeError), 2)

    def test_reused_candidate_pid(self):
        self.rollback('same_pid', RuntimeError, 2)

    def test_candidate_stopped_after_handshake(self):
        self.rollback('stopped', RuntimeError, 2)

    def test_unavailable_old_window(self):
        self.rollback('unavailable', RuntimeError, 1)

    def test_candidate_focus_differs_in_second_window(self):
        self.rollback('wrong', (ValueError, RuntimeError), 2)

    def test_old_state_changed_before_mark(self):
        self.rollback('stale', RuntimeError, 1)

    def test_retirement_failure_is_after_commit(self):
        with rebuild.Supervisor('x11', 'vulkan') as run:
            self.children[0].finish.side_effect = TimeoutError('teardown')
            with self.assertRaisesRegex(RuntimeError, 'Switched'):
                run.rebuild(1)
            self.assertEqual(run.pid, 101)
            self.assertIs(run.client, self.clients[-1])
            self.assertFalse(self.dirs[0].exists())
            self.assertTrue(self.dirs[1].is_dir())
        self.assert_clean()

    def test_no_silent_downgrade_after_v2_restart(self):
        with rebuild.Supervisor('x11', 'vulkan') as run:
            run.rebuild(2)
            run.rebuild(2)
            current = run.pid
            with self.assertRaises(ValueError):
                run.rebuild(1)
            self.assertEqual(run.pid, current)
            self.assertEqual(rebuild.snapshot(run.client)['schema'], 2)
        self.assert_clean()

    def test_edit_after_reading_a_but_before_commit(self):
        self.rollback('late', RuntimeError, 2)

    def test_candidate_refused_activation_resumes_old_input(self):
        self.rollback('activation', RuntimeError, 2)
        self.assertEqual(self.actions[-3:], ['hold', 'activate', 'resume'])


if __name__ == '__main__':
    unittest.main()
