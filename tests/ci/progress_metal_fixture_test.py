"""Cocoa S1 launch and transcript checks. No build or device required."""
from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import probe_progress as probe
from progress_report_fixture_test import CASES, REJECTED


def cocoa(case):
    return CASES[case].replace('wayland', 'cocoa').replace('vulkan', 'metal')


class MetalProgressTests(unittest.TestCase):
    def test_metal_requires_cocoa_and_consistent_target(self):
        for case in ('effect', 'combined'):
            text = cocoa(case)
            error = REJECTED if case == 'combined' else ''
            for system, backend in [('wayland', 'metal'), ('cocoa', 'vulkan')]:
                wrong = text.replace('cocoa', system).replace('metal', backend)
                with self.assertRaises(ValueError):
                    probe.audit(case, system, backend, wrong, error)
                with self.assertRaises(ValueError):
                    probe.audit(case, 'cocoa', 'metal', wrong, error)

    def test_one_metal_package_for_both_effect_runs(self):
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.object(probe, 'ROOT', root))
        self.enterContext(patch.object(sys, 'platform', 'darwin'))
        self.enterContext(patch.dict(os.environ, CGPUI_RENDERER='dx12', CGPUI_LINUX_BACKEND='wayland'))
        self.enterContext(redirect_stdout(StringIO()))
        exes = {name: root / name for name in probe.OWNERS}
        self.enterContext(patch.object(probe, 'binaries', return_value=(exes, dict(sha256={}))))
        cases = ['observation', 'capture', 'live', 'effect', 'combined']
        runs = iter(cases)

        def launch(args, **kwargs):
            if args[0] == sys.executable:
                self.assertEqual(args[-4:-1], ['--target', 'metal', '-o'])
                args[-1].write_bytes(b'msl')
                return subprocess.CompletedProcess(args, 0)
            case = next(runs)
            self.assertEqual(args[1], 'metal')
            self.assertFalse(any(k.startswith('CGPUI_') for k in kwargs['env']))
            error = REJECTED if case in ('combined', 'live') else ''
            return subprocess.CompletedProcess(args, 0, cocoa(case).encode(), error.encode())

        with patch.object(subprocess, 'run', side_effect=launch) as calls:
            self.assertEqual(probe.main(['--system', 'cocoa']), 0)
        pack, _, _, _, effect, combined = calls.call_args_list
        self.assertEqual(effect.args[0][2:], [pack.args[0][-1]])
        self.assertEqual(combined.args[0][2:], ['--effect', pack.args[0][-1]])
        report, = root.rglob('report.json')
        checks = json.loads(report.read_text())['checks']
        self.assertEqual([c['case'] for c in checks], cases)
        self.assertTrue(all(c['physical'] == 'unverified' for c in checks))


if __name__ == '__main__':
    unittest.main()
