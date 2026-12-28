"""Check mcpp evidence and binary selection without building or opening sockets."""
from io import StringIO
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import media_range_smoke as smoke

SUITES = {
    'media_range': {'range_protocol_test', 'range_wave_test', 'range_session_test'},
    'media_range_avi': {'range_avi_test', 'range_avi_index_test', 'range_avi_sync_test'},
    'media_http': {'http_wave_policy_test', 'http_wave_loopback_test'},
    'media_http_avi': {'http_avi_loopback_test'},
    'media_range_mjpeg': {'range_mjpeg_test', 'range_mjpeg_sync_test'},
    'media_http_mjpeg': {'http_mjpeg_loopback_test'},
}


def report(suite):
    cases = smoke.CHECKS[suite]
    member = 'cgpui.tests-' + suite.replace('_', '-')
    log = f"   Workspace building member '{member}'\n"
    log += ''.join(f'   Compiling {name} (test)\n' for name in cases)
    for name, marker in reversed(cases.items()):  # Run order need not match compilation order.
        log += f'{name} ... ok (0.09s)\n{marker}\n\n'
    return log + (f'\n test result ok. {len(cases)} passed; 0 failed; finished in 38.07s '
                  '(plan 0.61s · build 36.88s · run 0.58s)\n')


class EvidenceTests(unittest.TestCase):
    def test_single_executable_streams_before_result(self):
        suite = 'media_http_avi'
        (name, marker), = smoke.CASES[suite].items()
        status = f'{name} ... ok (0.10s)'
        run = f'     Running bin/{name}'
        block = f'{run}\n{marker}\n{status}'
        log = report(suite).replace(f'{name} ... ok (0.09s)\n{marker}', block)
        smoke.verify_suite(suite, log)
        smoke.verify_suite(suite, log.replace('\n', '\r\n'))
        for bad in (log.replace(run, ''), log.replace(run, run + '\n' + run),
                    log.replace(run, run + '_other'), log.replace(marker, marker + '\nextra'),
                    log.replace(marker, 'SKIP: ' + marker), log.replace(marker, ''),
                    log.replace(block, f'{marker}\n{run}\n{status}'), log + marker + '\n'):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                smoke.verify_suite(suite, bad)
        multi = report('media_http')
        name, marker = next(iter(smoke.CASES['media_http'].items()))
        with self.assertRaises(ValueError):
            smoke.verify_suite('media_http', multi.replace(f'{name} ... ok (0.09s)\n{marker}',
                               f'     Running bin/{name}\n{marker}\n{name} ... ok (0.09s)'))

    def test_every_registered_program_has_one_complete_marker(self):
        self.assertEqual({k: set(v) for k, v in smoke.CASES.items()}, SUITES)
        for suite, cases in smoke.CASES.items():
            log = report(suite)
            smoke.verify_suite(suite, log)
            for name, marker in cases.items():
                source = Path(__file__).resolve().parents[1] / suite / (name + '.cpp')
                self.assertIn('"' + marker + r'\n"', source.read_text(encoding='utf-8'))
                program = f'{name} ... ok (0.09s)\n'
                for bad in (log.replace(program, ''), log.replace(program, program * 2),
                            log.replace(program, 'other_test ... ok (0.09s)\n'),
                            log.replace(marker, ''), log.replace(marker, marker + ' EXTRA'),
                            log.replace(marker, 'SKIP: missing fixture'), log + marker + '\n'):
                    with self.subTest(suite=suite, name=name, bad=bad), self.assertRaises(ValueError):
                        smoke.verify_suite(suite, bad)

    def test_markers_are_bound_to_programs_not_just_present(self):
        suite = 'media_range_avi'
        log = report(suite)
        first, second, _ = smoke.CASES[suite].values()
        exchanged = log.replace(first, '%first%').replace(second, first).replace('%first%', second)
        with self.assertRaises(ValueError):
            smoke.verify_suite(suite, exchanged)

    def test_wrong_member_counts_or_mixed_evidence(self):
        log = report('media_http')
        member, summary = log.splitlines()[0], log.splitlines()[-1]
        foreign = smoke.CASES['media_http_avi']['http_avi_loopback_test']
        for bad in (log.replace(member, ''), log.replace('tests-media-http', 'tests-media-http-avi'),
                    member + '\n' + log, log.replace(summary, ''), log + summary + '\n',
                    log.replace('2 passed', '1 passed'), log.replace('0 failed', '1 failed'),
                    log + ' test result failed. 0 passed; 1 failed; finished in 0.01s\n',
                    log + foreign + '\n', log + 'SKIP: missing fixture\n',
                    log + 'Range WAVE HTTP: seek, EOS, response rejection OK (loopback only)\n'):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                smoke.verify_suite('media_http', bad)
        with self.assertRaises(ValueError):
            smoke.verify_suite('other', log)

    def test_invalid_cli_stops_before_any_command(self):
        with patch.object(subprocess, 'run') as run, patch.object(sys, 'stderr', StringIO()):
            for argv in (['--profile'], ['--profile', 'invalid'], ['--loop'], ['--loopback=1'], ['--audio']):
                with self.subTest(argv=argv):
                    with self.assertRaises(SystemExit) as exc:
                        smoke.main(argv)
                    self.assertEqual(exc.exception.code, 2)
            run.assert_not_called()


def artifact(path):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b'fixture')
    return path


def build_row(root, suite, windows, target=None):
    program = 'http_' + smoke.LOOPBACK[suite] + '_loopback_test'
    member = 'tests-' + suite.replace('_', '-')
    platform = 'x86_64-windows-msvc' if windows else 'x86_64-linux-gnu'
    directory = (target or root / 'target') / platform / 'd96c1c7c47e245e0'
    source = artifact(root / 'tests' / suite / (program + '.cpp'))
    obj = artifact(directory / 'obj' / ('cgpui_' + member) / (program + ('.obj' if windows else '.o')))
    exe = artifact(directory / 'bin' / member / (program + ('.exe' if windows else '')))
    return dict(file=str(source), directory=str(directory), output=str(obj)), exe


class BinaryTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve() / 'workspace'

    def test_exact_http_source_and_platform_suffix(self):
        for windows in (True, False):
            for suite in ('media_http', 'media_http_avi', 'media_http_mjpeg'):
                row, exe = build_row(self.root, suite, windows)
                with self.subTest(windows=windows, suite=suite):
                    self.assertEqual(smoke.select_binary(self.root, suite, [row], windows), exe)
                    with self.assertRaises(ValueError):
                        smoke.select_binary(self.root, suite, [row], not windows)

    def test_no_stale_or_ambiguous_database_fallback(self):
        suite = 'media_http'
        row, exe = build_row(self.root, suite, True)
        other, _ = build_row(self.root, 'media_http_avi', True)
        outside, _ = build_row(self.root, suite, True, self.root.parent / 'target')
        escaped = artifact(self.root.parent / Path(row['output']).name)
        for rows in (None, [], [{}], [row, dict(row)], [other], [outside],
                     [dict(row, output=str(escaped))], [dict(row, output=other['output'])]):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                smoke.select_binary(self.root, suite, rows, True)
        with self.assertRaises(ValueError):
            smoke.select_binary(self.root, 'media_range', [row], True)
        self.assertEqual(smoke.select_binary(self.root, suite, [other, row], True), exe)

    def test_missing_source_and_missing_or_empty_build_products(self):
        for missing in ('file', 'output', 'binary', 'empty_object', 'empty_binary'):
            row, exe = build_row(self.root, 'media_http_avi', False)
            if missing == 'empty_binary':
                exe.write_bytes(b'')
            elif missing == 'empty_object':
                Path(row['output']).write_bytes(b'')
            elif missing == 'binary':
                exe.rename(exe.with_name('http_wave_loopback_test'))
            else:
                Path(row[missing]).unlink()
            with self.subTest(missing=missing), self.assertRaises(ValueError):
                smoke.select_binary(self.root, 'media_http_avi', [row], False)


if __name__ == '__main__':
    unittest.main()
