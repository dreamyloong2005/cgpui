"""Synthetic H2 transcripts; no native child, compiler, graphics driver or window."""
from contextlib import redirect_stderr, redirect_stdout
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import live_effect_matrix as matrix
from live_effect_report import diff_report

SYSTEMS = {'win32': ('win32', ('dx12', 'vulkan')), 'x11': ('linux', ('vulkan',)),
           'wayland': ('linux', ('vulkan',)), 'cocoa': ('darwin', ('metal',))}
SLOTS = {'dx12': ['dx_vs', 'dx_ps'], 'vulkan': ['vk_vs', 'vk_ps'], 'metal': ['msl_vs', 'msl_ps']}
SLOTS['dual'] = SLOTS['dx12'] + SLOTS['vulkan']


def digest(text):
    return sha256(text.encode()).hexdigest()


def package(target, revision):
    color = 'red' if revision in (3, 4) else 'green'
    return dict(target=target, revision=revision, version=1 if target == 'dual' else 2, compiler='2026.1-fixture',
                package_sha256=digest(target + color), receipt_sha256=digest(target + color + 'receipt'),
                wrapper_sha256=digest('metal' if target == 'metal' else 'shared'),
                dependencies={'progress.slang': digest('progress'), 'color.slang': digest(color)},
                stages={name: digest(name + color) for name in SLOTS[target]})


class MatrixTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.exe = self.root / 'mock probe.exe'
        self.exe.write_bytes(b'fixture')
        self.enterContext(redirect_stdout(StringIO()))
        self.enterContext(redirect_stderr(StringIO()))
        self.enterContext(patch('subprocess.Popen', side_effect=AssertionError('unexpected process')))
        self.enterContext(patch.object(matrix, 'run', self.probe))
        self.enterContext(patch.object(matrix, 'package_evidence', self.evidence))
        self.calls, self.fault, self.index = [], '', 0

    def probe(self, exe, backend, folder, report, measure=False, system='win32', *, target=None, reject_target=False):
        self.assertEqual(exe, self.exe)
        self.assertFalse(measure and reject_target)
        mode = 'reject' if reject_target else 'measure' if measure else 'trace'
        self.calls.append((system, backend, target, mode))
        if self.fault == 'run':
            raise RuntimeError('native exit')
        if self.fault == 'exe':
            self.exe.write_bytes(b'replaced')
        target = target or 'dual'
        self.current = folder, target, 55 if measure else 5
        fault = self.fault if measure else ''
        adapter = 'Different GPU' if fault == 'adapter' else 'Fixture GPU'
        trace = 'off' if measure else 'ok'
        software = int(self.fault == 'software')
        steps = [f'step {i} revision={r} frame={i+1} other_frame={i+2} system={system} '
                 f'pixels=ok attribution=ok trace={trace} software={software} {adapter}'
                 for i, r in enumerate((1, 1, 2, 3, 3, 5))]
        line = f'diff 7 1 {self.current[2]} {2 if fault == "scale" else 1} 400 240 0 ' + '0000ffff' * 64
        diff_report(report, backend, system, steps, line, self.current[2], measure, requested_target=target)
        if measure:
            samples = [dict(revision=6+i, a=7+i, b=8+i, us=150-i,
                            package_sha256=package(target, 5 if i % 2 else 3)['package_sha256']) for i in range(50)]
            data = dict(requested_target=target, samples=samples, p50_us=125, p95_us=148)
            if fault == 'missing':
                samples.pop()
            if fault == 'first':
                samples[0]['b'] = 7
            if fault == 'repeat':
                samples[30]['a'] = samples[29]['a']
            if fault == 'program':
                samples[30]['package_sha256'] = samples[29]['package_sha256']
            if fault == 'no-program':
                samples[17].pop('package_sha256')
            if fault == 'revision':
                samples[8]['revision'] += 1
            if fault == 'zero':
                samples[-1]['us'] = 0
            if fault in ('p50_us', 'p95_us'):
                data[fault] += 1
            (report / 'timings.json').write_text(json.dumps(data), encoding='utf8')
        if reject_target:
            wrong = package('dx12' if backend == 'vulkan' else 'vulkan', 4)
            if self.fault == 'r4-target':
                wrong = package(backend, 4)
            if self.fault in ('r4-source', 'r4-other'):
                wrong['dependencies']['color.slang'] = digest('green' if self.fault == 'r4-source' else 'blue')
            if self.fault == 'r4-version':
                wrong['version'] = 1
            (report / 'rejection.json').write_text(json.dumps(wrong), encoding='utf8')
        elif fault != 'no-syntax':
            row = dict(revision=4, line=1, column=36, diagnostic='color.slang: error 20002: syntax error.',
                       compiler_exit=-11, abnormal_exit=True, preserved=package(target, 3))
            if fault == 'wrong-file':
                row['diagnostic'] = 'progress.slang: error 20002: syntax error.'
            if fault == 'lost-exit':
                row['abnormal_exit'] = False
            if fault == 'changed-r3':
                row['preserved']['package_sha256'] = digest('changed')
            (report / 'syntax.json').write_text(json.dumps(row), encoding='utf8')

    def evidence(self, folder, target):
        self.assertEqual((folder, target), self.current[:2])
        result = package(target, self.current[2])
        if self.fault == 'version':
            result['version'] = 3 - result['version']
        if self.current[2] == 55:
            if self.fault == 'stage':
                result['stages'][SLOTS[target][0]] = digest('changed')
            if self.fault == 'slot':
                result['stages'].popitem()
            if self.fault == 'source':
                result['dependencies']['progress.slang'] = digest('new')
            if self.fault == 'stale':
                result['revision'] = 5
            if self.fault in ('compiler', 'wrapper_sha256', 'package_sha256', 'receipt_sha256'):
                result[self.fault] = digest('other')
        return result

    def drive(self, system='win32', fault='', host=None):
        self.index += 1
        self.calls, self.fault = [], fault
        self.output = self.root / f'run {self.index}'
        self.args = [str(self.exe), '--system', system, '--output', str(self.output)]
        with patch.object(sys, 'platform', host or SYSTEMS[system][0]):
            return matrix.main(self.args)

    def test_native_matrix(self):
        for system, (_, backends) in SYSTEMS.items():
            with self.subTest(system=system):
                self.assertEqual(self.drive(system), 0)
                summary = json.loads((self.output / 'matrix.json').read_bytes())
                self.assertEqual(summary['probe_sha256'], digest('fixture'))
                self.assertEqual((summary['system'], summary['physical'], summary['software']),
                                 (system, 'unverified', False))
                expected = [(system, b, t, m) for b in backends for t in ([b] if b == 'metal' else [None, b])
                            for m in ('trace', 'measure')] + [(system, b, b, 'reject') for b in backends]
                self.assertCountEqual(self.calls, expected)
                self.assertEqual(len(self.calls), {'win32': 10, 'x11': 5, 'wayland': 5, 'cocoa': 3}[system])
                self.assertCountEqual([(system, c['backend'], None if c['package']['target'] == 'dual'
                                        else c['package']['target'], c['mode']) for c in summary['cases']], expected)
                for case in summary['cases']:
                    if case['mode'] == 'measure':
                        self.assertEqual(case['timing'], dict(count=50, p50_us=125, p95_us=148))
                    if case['mode'] == 'reject':
                        self.assertEqual(case['rejected']['revision'], 4)
                    else:
                        self.assertTrue(case['syntax']['abnormal_exit'])
                        self.assertEqual(case['syntax']['compiler_exit'], -11)
                    for name, value in case['files'].items():
                        self.assertEqual(value, sha256((self.output / case['case'] / name).read_bytes()).hexdigest())

    def test_fail_fast_and_no_reuse(self):
        for fault in ('run', 'software', 'version', 'exe'):
            with self.subTest(fault=fault):
                self.assertEqual(self.drive(fault=fault), 1)
                self.assertEqual(len(self.calls), 1)
                self.assertFalse((self.output / 'matrix.json').exists())
                with patch.object(sys, 'platform', 'win32'):
                    self.assertEqual(matrix.main(self.args), 1)
                self.assertEqual(len(self.calls), 1)

    def test_completed_matrix_is_never_overwritten(self):
        self.assertEqual(self.drive('cocoa'), 0)
        path = self.output / 'matrix.json'
        original = path.read_bytes()
        with patch.object(sys, 'platform', 'darwin'):
            self.assertEqual(matrix.main(self.args), 1)
        self.assertEqual(path.read_bytes(), original)
        self.assertEqual(len(self.calls), 3)

    def test_identity_program_rejection_and_timing_faults(self):
        for fault in ('adapter', 'scale', 'compiler', 'source', 'stage', 'slot', 'stale', 'wrapper_sha256',
                      'package_sha256', 'receipt_sha256', 'r4-target', 'r4-source', 'r4-version',
                      'no-syntax', 'wrong-file', 'lost-exit', 'changed-r3', 'program', 'no-program', 'r4-other',
                      'missing', 'first', 'repeat', 'revision', 'zero', 'p50_us', 'p95_us'):
            with self.subTest(fault=fault):
                self.assertEqual(self.drive('wayland', fault), 1)
                self.assertFalse((self.output / 'matrix.json').exists())

    def test_bad_host_never_starts(self):
        for host, system in [('win32', 'cocoa'), ('linux', 'win32'), ('darwin', 'wayland')]:
            with self.subTest(host=host), self.assertRaises(SystemExit):
                self.drive(system, host=host)
            self.assertFalse(self.calls)
            self.assertFalse(self.output.exists())


if __name__ == '__main__':
    unittest.main()
