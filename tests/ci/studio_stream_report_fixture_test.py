"""Offline Ctrl+8 report tests; no renderer, native window or timing dependency."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import studio_stream_report as report


def log(mode, run=0):
    points = 1_000_000 if mode == 'control' else 1_286_720
    visible = 250_000 if mode == 'history' else points
    uploads = 70 if mode == 'full' else 0
    return ('Test GPU (图形) software=0 scale=1.5 plot=719x816\r\n'
            f'studio.stream input=injected physical=unverified endpoint=after_frame mode={mode} '
            f'system=win32 backend=dx12 warmup=5 rounds=30 points={points} visible={visible} '
            f'uploads_including_warmup={uploads} requested_bytes={164277120 if uploads else 0} '
            f'max_parsed=1 max_projected=1 edit_p50_ms={4 + run} edit_p95_ms={10 + run} '
            'edit_build_p50_ms=0.01 edit_build_p95_ms=2.1 undo_p50_ms=5.4 undo_p95_ms=15 '
            'undo_build_p50_ms=9e-03 undo_build_p95_ms=2 source=restored\r\n')


class StreamReportTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.logs = [self.write(mode, log(mode)) for mode in ('control', 'history', 'full')]

    def write(self, name, text):
        path = self.root / f'{name} log.txt'
        path.write_bytes(text.encode('utf-8-sig'))
        return path

    def run_report(self, paths, ok=True, backend='dx12', system='win32', compact=False):
        args = ['--backend', backend, '--system', system, *map(str, paths)]
        if compact:
            args.append('--compact')
        with redirect_stdout(StringIO()) as out, redirect_stderr(StringIO()) as err:
            code = report.main(args)
        if ok:
            self.assertEqual(code, 0, err.getvalue())
            self.assertFalse(err.getvalue())
            return json.loads(out.getvalue())
        self.assertNotEqual(code, 0)
        self.assertTrue(err.getvalue())
        self.assertEqual(out.getvalue(), '')

    def test_compact_requires_balanced_matching_payloads(self):
        def packed(values, run=0):
            payloads = ','.join(map(str, values))
            return log('full', run).replace('mode=full', 'mode=compact').replace(
                '164277120', f'{sum(values)} payloads={payloads}')
        values = [512, 1024] * 35
        logs = self.logs + [self.write('compact', packed(values))]
        self.run_report(logs, False)
        self.run_report(self.logs, False, compact=True)
        logs += [self.write(m + '-2', log(m, 1)) for m in ('full', 'history', 'control')]
        logs.append(self.write('compact-2', packed(values, 1)))
        modes = self.run_report(logs, compact=True)['modes']
        self.assertEqual(modes['compact'], dict(modes['full'], requested_bytes=sum(values)))
        self.write('compact-2', packed(values[::-1], 1))
        self.run_report(logs, False, compact=True)
        for bad in (values[:-1], values + [512], *([n] + values[1:] for n in (0, 513, 1760256))):
            self.write('compact', packed(bad))
            self.run_report(logs[:4], False, compact=True)
        for bad in ('', 'payloads=512', 'payloads=512,' + '512,' * 69, 'payloads=' + ','.join(['512'] * 70)):
            text = log('full').replace('mode=full', 'mode=compact').strip() + ' ' + bad
            self.write('compact', text)
            self.run_report(logs[:4], False, compact=True)
        self.write('full', log('full').strip() + ' payloads=512')
        self.run_report(self.logs, False)

    def test_median_of_independent_percentiles_not_mean_or_pool(self):
        logs = [*self.logs]
        for i in (101, 2):
            for mode in ('full', 'history', 'control'):
                logs.append(self.write(f'{mode}-{i}', log(mode, i)))
        result = self.run_report(reversed(logs))
        self.assertEqual(result['adapter'], 'Test GPU (图形)')
        self.assertFalse(result['software'])
        self.assertEqual(result['plot'], dict(width=719, height=816))
        self.assertEqual(result['processes_per_mode'], 3)
        self.assertEqual(result['physical'], 'unverified')
        self.assertEqual(result['aggregation'], 'median_of_process_percentiles')
        modes = result['modes']
        self.assertEqual(modes['control']['points'], 1_000_000)
        self.assertEqual(modes['history']['visible'], 250_000)
        self.assertEqual(modes['full']['requested_bytes'], 164_277_120)
        for mode in modes.values():
            self.assertEqual(mode['median'], {
                'edit_p50_ms': 6, 'edit_p95_ms': 12, 'edit_build_p50_ms': 0.01,
                'edit_build_p95_ms': 2.1, 'undo_p50_ms': 5.4, 'undo_p95_ms': 15,
                'undo_build_p50_ms': 0.009, 'undo_build_p95_ms': 2})
        self.assertEqual(self.run_report(logs[:6])['modes']['full']['median']['edit_p50_ms'], 54.5)

    def test_cli_unix_and_windows_paths_with_spaces(self):
        for system, backend in [('x11', 'vulkan'), ('wayland', 'vulkan'), ('win32', 'vulkan'), ('cocoa', 'metal')]:
            files = []
            for mode in ('control', 'history', 'full'):
                data = (log(mode).replace('win32', system).replace('dx12', backend)
                        .replace('software=0 scale=1.5 plot=719x816', 'software=1 scale=1 plot=480x544')
                        .replace('164277120', '73113600').replace('\r\n', '\n'))
                files.append(self.write(mode, 'slow-frame diagnostic\n' + data))
            cmd = [sys.executable, report.__file__, '--backend', backend, '--system', system, *files]
            run = subprocess.run(cmd, capture_output=True, check=False)
            self.assertEqual(run.returncode, 0, run.stderr)
            result = json.loads(run.stdout)
            self.assertTrue(result['software'])
            self.assertEqual(result['system'], system)
            self.assertEqual(result['modes']['full']['requested_bytes'], 73_113_600)

    def test_reject_duplicates_unbalanced_and_unreadable(self):
        for extra in (self.logs[0], self.write('copy', log('control')),
                      self.write('extra', log('control', 1)), self.root, self.root / 'missing'):
            self.run_report([*self.logs, extra], False)
        self.run_report(self.logs[:2], False)
        duplicates = [self.write('copy-' + m, log(m)) for m in ('control', 'history', 'full')]
        self.run_report(self.logs * 2, False)
        self.run_report(self.logs + duplicates, False)
        self.logs[0].write_bytes(b'\xff')
        self.run_report(self.logs, False)

    def test_reject_missing_or_ambiguous_evidence_even_with_success(self):
        header, line = log('full').splitlines()
        for data in ('', line, header, f'{header}\n{header}\n{line}', f'{header}\n{line}\n{line}',
                     log('full') * 2, log('full') + 'FAILED\n', 'other timeout\n' + log('full'),
                     log('full') + 'timed OUT\n', log('full') + 'studio.stream: aborted\n',
                     f'{header}\n{line} mode=full', f'{header}\n{line} junk',
                     f'{header}\n{line} edit_p50_ms=5', f'{header}\n{line} extra=1'):
            with self.subTest(data=data):
                self.write('full', data)
                self.run_report(self.logs, False)

    def test_reject_malformed_counters_device_or_result(self):
        changes = [('Test GPU', 'Other GPU'), ('software=0', 'software=1'), ('scale=1.5', 'scale=1'),
                   ('plot=719', 'plot=0'), ('719x816', '8193x1'), ('719x816', '4000x4000'),
                   ('scale=1.5', 'scale=nan'), ('scale=1.5', 'scale=-1'), ('software=0', 'software=2'),
                   ('dx12', 'vulkan'), ('win32', 'wayland'), ('injected', 'hardware'),
                   ('unverified', 'verified'), ('after_frame', 'before_frame'), ('restored', 'lost'),
                   ('mode=full', 'mode=other'), ('rounds=30', 'rounds=31'), ('warmup=5', 'warmup=0'),
                   ('max_parsed=1', 'max_parsed=0'), ('max_parsed=1', 'max_parsed=4'),
                   ('max_projected=1', 'max_projected=2'), ('points=1286720', 'points=1286719'),
                   ('visible=1286720', 'visible=250000'), ('warmup=70', 'warmup=60'),
                   ('164277120', '-1'), ('164277120', '164277119'), ('164277120', '1.6427712e8')]
        for old, new in changes:
            with self.subTest(old=old, new=new):
                self.assertIn(old, log('full'))
                self.write('full', log('full').replace(old, new))
                self.run_report(self.logs, False)
        self.write('full', log('full'))
        for mode in ('control', 'history'):
            self.write(mode, log(mode).replace('plot=719', 'plot=720'))
            self.run_report(self.logs, False)
            self.write(mode, log(mode).replace('requested_bytes=0', 'requested_bytes=1'))
            self.run_report(self.logs, False)
            self.write(mode, log(mode))
        self.run_report(self.logs, False, backend='vulkan')
        self.run_report(self.logs, False, system='x11')

    def test_impossible_plots_even_with_matching_bytes_and_consistent_header(self):
        for width, height in ((0, 816), (100, 10), (8200, 500), (4096, 4096)):
            for mode in ('control', 'history', 'full'):
                data = log(mode).replace('719x816', f'{width}x{height}')
                self.write(mode, data.replace('164277120', str(width * height * 4 * 70)))
            with self.subTest(width=width, height=height):
                self.run_report(self.logs, False)

    def test_reject_invalid_or_out_of_order_times(self):
        for token in log('full').split():
            if '_ms=' not in token:
                continue
            key = token.partition('=')[0]
            for value in ('-1', 'nan', 'Inf', '1e309', '1_0', '', '60000', '0'):
                with self.subTest(key=key, value=value):
                    self.write('full', log('full').replace(token, f'{key}={value}'))
                    self.run_report(self.logs, False)
        for old, new in [('edit_p50_ms=4', 'edit_p50_ms=11'), ('undo_p95_ms=15', 'undo_p95_ms=5'),
                         ('0.01', '2.2'), ('9e-03', '2.5'), ('2.1', '11')]:
            self.write('full', log('full').replace(old, new))
            self.run_report(self.logs, False)


if __name__ == '__main__':
    unittest.main()
