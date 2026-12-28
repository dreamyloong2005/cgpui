"""Synthetic monotonic markers: evidence bounds, launch rotation, and failure handling."""
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_elf_timing as timing


class TimingTests(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.programs = {}
        for name in ('base', 'direct', 'gc'):
            exe = self.root / name / 'lab_studio'
            exe.parent.mkdir()
            exe.write_bytes(name.encode())
            self.programs[name] = exe, sha256(name.encode()).hexdigest()

    def test_rotate_warmup_threshold_and_logging(self):
        order, clocks = [], iter(range(1_000, 2_000_000, 1_000))

        def run(args, *, cwd, env, stdout, stderr, timeout):
            name = cwd.name
            self.assertEqual(args, [self.programs[name][0]])
            self.assertEqual(env['CGPUI_EXIT_AFTER_FIRST_FRAME'], '1')
            self.assertEqual(env['CGPUI_STUDIO_FIRST_FRAME'], '1')
            self.assertEqual(env['CGPUI_LINUX_BACKEND'], 'x11')
            self.assertNotIn('CGPUI_PDF_FIXTURE', env)
            self.assertNotIn('CGPUI_PDFIUM', env)
            i = len(order)
            # All warm-ups are slow; the final sample is slow but not in P95.
            duration = 900 if i // 3 in (0, 30) else {'base': 100, 'direct': 105, 'gc': 106}[name]
            stdout.write(f'studio-first-frame-v1 {1000 + i * 2000 + duration}\n'.encode())
            order.append(name)
            return subprocess.CompletedProcess(args, 0)

        folder = self.root / 'trial'
        with (patch.dict(os.environ, CGPUI_PDFIUM='/pdfium', CGPUI_PDF_FIXTURE='/pdf'),
              patch.object(timing, '_stamp', side_effect=clocks), patch('subprocess.run', side_effect=run)):
            result = timing.measure(self.programs, folder, 'x11', 30)
        names = list(self.programs)
        self.assertEqual(order, names + (names + names[1:] + names[:1] + names[2:] + names[:2]) * 10)
        self.assertEqual([r['variant'] for r in result['runs']], order)
        self.assertEqual([r['round'] for r in result['runs']], [i // 3 for i in range(93)])
        self.assertEqual(len(list(folder.glob('*.txt'))), 93)
        self.assertEqual(len(list(folder.glob('*.err'))), 93)
        self.assertEqual(result['baseline'], 'base')
        self.assertFalse(result['short_run'])
        self.assertEqual(result['review'], ['gc'])
        stats = result['variants']['direct']
        self.assertEqual((stats['p50'], stats['p95'], stats['p99'], stats['mad_ns']), (105, 105, 900, 0))
        self.assertEqual(stats['p95_delta_pct'], 5)
        self.assertEqual(result['runs'][3]['launch_to_present_ns'], 100)
        json.dumps(result, allow_nan=False)

    def test_reject_noncanonical_duplicate_and_out_of_bounds_times(self):
        marker = b'studio-first-frame-v1 101\n'
        for i, raw in enumerate([b'', marker * 2, marker.rstrip(), marker.replace(b'v1', b'v2'),
                                 *(marker.replace(b'101', n) for n in
                                   (b'-1', b'100', b'0', b'200', b'0201', b'1234', b'1.02', b'102\r'))]):
            def run(args, **kwargs):
                kwargs['stdout'].write(raw)
                return subprocess.CompletedProcess(args, 0)
            folder = self.root / f'bad-{i}'
            with (self.subTest(raw=raw), patch.object(timing, '_stamp', side_effect=[100, 200]),
                  patch('subprocess.run', side_effect=run), self.assertRaises(ValueError)):
                timing.measure(self.programs, folder, 'wayland', 2)
            self.assertEqual(next(folder.glob('*.txt')).read_bytes(), raw)
            self.assertFalse((folder / 'report.json').exists())

    def test_reject_failure_even_with_good_marker(self):
        for failure in ('stderr', 'returncode', 'changed'):
            def run(args, **kwargs):
                kwargs['stdout'].write(b'studio-first-frame-v1 101\n')
                if failure == 'stderr':
                    kwargs['stderr'].write(b'runtime error')
                if failure == 'changed':
                    args[0].write_bytes(b'new')
                return subprocess.CompletedProcess(args, int(failure == 'returncode'))
            with (self.subTest(failure=failure), patch.object(timing, '_stamp', side_effect=[100, 200]),
                  patch('subprocess.run', side_effect=run), self.assertRaises(ValueError)):
                timing.measure(self.programs, self.root / failure, 'x11', 1)

    def test_preflight_before_launch(self):
        trial = self.root / 'trial'
        with patch('subprocess.run') as run:
            for n in (0, True, 1001):
                with self.assertRaises(ValueError):
                    timing.measure(self.programs, trial, 'wayland', n)
            with self.assertRaises(FileExistsError):
                timing.measure(self.programs, self.root, 'x11', 2)
            with self.assertRaises(ValueError):
                timing.measure(self.programs | {'../bad': self.programs['base']}, trial, 'x11', 2)
            self.programs['gc'][0].write_bytes(b'changed')
            with self.assertRaises(ValueError):
                timing.measure(self.programs, trial, 'wayland', 2)
            self.assertFalse(trial.exists())
            run.assert_not_called()

    def test_host_drift_between_rounds_stops_before_next_sample(self):
        settings = dict(cpu=['same'])
        with (patch.object(timing, 'unchanged', side_effect=[None, ValueError('drift')]) as check,
              patch.object(timing, '_one', return_value={'launch_to_present_ns': 42}) as run,
              self.assertRaisesRegex(ValueError, 'drift')):
            timing.measure(self.programs, self.root / 'drift', 'x11', 4, settings=settings)
        self.assertEqual(check.call_count, 2)
        check.assert_called_with(settings)
        self.assertEqual(run.call_count, len(self.programs))
