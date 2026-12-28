"""The source probe must fail on stale code, an unrelated build failure or lost state."""
from contextlib import redirect_stderr
from io import StringIO
from pathlib import Path
from subprocess import CalledProcessError
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import preview_source_probe as source
import rebuild_progress
from preview_state import migrate


class Trial:
    def __init__(self, app, fault):
        self.app, self.fault = app, fault
        self.steps, self.files = [], {}
        self.start(1, 50)

    def start(self, version, step):
        self.pid = len(self.steps) + 1
        self.steps.append(step)
        self.client = SimpleNamespace(child=SimpleNamespace(pid=self.pid), schema=version, device=('41', '0'))
        self.build = {'sha256': str(step)}

    def __enter__(self):
        self.files = self.read()
        return self

    def __exit__(self, *args):
        if self.fault != 'live-final':
            self.client.child.pid = None

    def read(self):
        return {f.name: f.read_text(encoding='utf-8') for f in self.app.iterdir()}

    def rebuild(self, version):
        current = self.read()
        changed, = [name for name in current if current[name] != self.files[name]]
        self.files = current
        if '#error' in current['policy.hpp']:
            if self.fault == 'accepted':
                return
            try:
                source.session.build_preview()
            except CalledProcessError:
                if self.fault == 'replaced':
                    self.pid = 99
                raise RuntimeError('Progress build failed') from None
        if self.fault != 'live-old':
            self.client.child.pid = None
        digest = self.build['sha256']
        fine = 'true' in current['policy.hpp']
        fine ^= '= !policy' in current['step.hpp']
        fine ^= '= !fine' in current['preview.cpp']
        self.start(version, 5 if fine else 50)
        if self.fault == 'stale' and changed == 'step.hpp':
            self.build['sha256'] = digest


class SourceTests(unittest.TestCase):
    def exercise(self, fault=None):
        with TemporaryDirectory() as tmp:
            app = Path(tmp)
            (app / 'preview.cpp').write_text('lab::Progress scene;\n')
            trial = Trial(app, fault)
            message = f'policy.hpp:1:2: error: #error {source.FAULT}'
            if fault == 'unrelated':
                message = 'step.hpp(1): fatal error C1189: #error: ' + source.FAULT
            failure = CalledProcessError(1, [], stderr=message.encode())

            def state(client):
                data = dict(scene='progress', schema=1, a=dict(percent=75, focus='demo/slider'),
                            b=dict(percent=75, focus=None))
                if fault == 'lost' and client.schema == 2:
                    data['a']['focus'] = None
                return migrate(data, client.schema)

            def act(run, name, key, expected):
                self.assertEqual(name, 'a')
                self.assertEqual(expected, 75 - run.steps[-1] if key == 'left' else 75)

            with (patch.object(source, 'build_preview', side_effect=failure),
                  patch.object(source, '_act', act), patch.object(source, 'snapshot', state)):
                return source._exercise(trial, app)

    def test_isolated_steps(self):
        report = self.exercise()
        self.assertEqual([s['step'] for s in report['stages']], [50, 5, 50, 5])
        self.assertTrue(report['compile_failure_rollback'] and report['clean_exit'])

    def test_reject_false_success(self):
        for fault in ('unrelated', 'accepted', 'replaced', 'stale', 'live-old', 'live-final', 'lost'):
            with self.subTest(fault=fault), self.assertRaises(RuntimeError):
                self.exercise(fault)

    def test_reject_invalid_cli_before_build(self):
        with patch.object(source, 'probe') as probe, redirect_stderr(StringIO()):
            args = ['--system', 'win32', '--backend', 'dx12', '--probe-source']
            with patch.object(sys, 'platform', 'win32'), self.assertRaises(SystemExit):
                rebuild_progress.main([*args, '--probe'])
            with patch.object(sys, 'platform', 'darwin'), self.assertRaises(SystemExit):
                rebuild_progress.main(['--system', 'cocoa', '--backend', 'metal', '--probe-source'])
            probe.assert_not_called()


if __name__ == '__main__':
    unittest.main()
