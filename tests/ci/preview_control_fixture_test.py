"""Fixed P0 workload controls, without opening a preview or sampling a desktop."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import tomllib
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import measure_preview_reload as cli
import preview_reload_probe as probe
from preview_reload_trace import Request, join

FRAME = '1 20 12 1 1 1 1 7 1'
EMPTY = '0 0 0 0 0 0 0 0 0'
ONE = f'2 1 32 32 {FRAME} {EMPTY}'
TWO = f'2 1 32 32 {FRAME} {FRAME}'
CALL = [Request(2, 'reload', 'a', 50)]


class ControlFixture(unittest.TestCase):
    def test_no_fictitious_second_frame(self):
        row, = join(ONE, CALL, single=True)
        self.assertEqual(list(row['frames']), ['a'])
        self.assertRaises(ValueError, join, ONE, CALL)
        self.assertRaises(ValueError, join, TWO, CALL, single=True)
        for verb in ('reload', 'tree', 'act'):
            self.assertRaises(ValueError, join, ONE, [Request(2, verb, 'b', 50)], single=True)

    def test_submit_cpu_bracket_and_coarse_clock(self):
        # Wall time, surrounding bracket, charged CPU. A coarse clock can tick
        # inside a short call, or remain unchanged for that entire call.
        def read(line, single=False):
            row, = join(line, CALL, native_submit=True, thread_cpu=True, single=single)
            return row['frames']
        frames = read(TWO + ' 4 6 0 3 7 15625000')
        self.assertEqual(frames['a']['submit_cpu_ns'], 0)
        self.assertEqual(frames['b']['submit_cpu_ns'], 15625000)
        self.assertEqual(frames['b']['submit_bracket_ns'], 7)
        self.assertEqual(read(ONE + ' 5 6 0 0 0 0', True)['a']['native_submit_ns'], 5)
        for suffix in ('', ' 5 0', ' 5 4 0 0 0 0', ' 5 8 0 0 0 0', ' 0 6 0 0 0 0',
                       ' 5 7 0 0 0 1', ' 5 7 0 0 1 0', ' 5 7 18446744073709551616 0 0 0'):
            self.assertRaises(ValueError, read, ONE + suffix, True)
        self.assertRaises(ValueError, join, TWO, CALL, thread_cpu=True)

    def test_controlled_layout_requires_local_unlocked_windows(self):
        from preview_layout_probe import require_desktop
        valid = dict(session='unlocked', remote=False)
        require_desktop(valid)
        for other in (None, {}, dict(valid, remote=True), dict(valid, session='locked'), dict(valid, session='unknown')):
            self.assertRaises(RuntimeError, require_desktop, other)

    def test_layout_checks_exclude_handshake_and_host_time(self):
        from preview_layout_probe import entry, correlate
        source = probe.entry((probe.ROOT / 'examples/inspector/preview.cpp').read_text('utf-8'))
        text = entry(source, 'covered')
        self.assertIn('[&, b]', text)
        self.assertIn('tick.runtime, b, true, false', text)
        self.assertIn('tick.runtime, b, false, true', entry(source, 'separated', True))
        self.assertLess(text.index('layout_checks::before('), text.index('reload_trace::begin()'))
        self.assertLess(text.index('reload_trace::polled('), text.index('layout_checks::after('))
        self.assertLess(text.index('layout_checks::after('), text.index('pipes.send('))
        self.assertRaises(ValueError, entry, source + 'reload_trace::begin();', 'separated')
        self.assertRaises(ValueError, entry, source, 'elsewhere')
        rows = join(TWO, CALL)
        stats = correlate('2 8 10 0\n', rows)
        self.assertEqual(stats, dict(samples=2, total_ns=18, peak_ns=10))
        self.assertEqual(rows[0]['layout_checks_ns'], [8, 10])
        self.assertEqual(rows[0]['occluder_checks'], 0)
        for bad in ('', '1 8 10 0', '2 0 10 0', '2 9 10 0', '2 8 10 0\n3 2 3 0', '2 8 10', '2 8 10 2'):
            self.assertRaises(ValueError, correlate, bad, rows)

    def test_occlusion_is_checked_by_the_host_at_both_boundaries(self):
        from preview_layout_probe import entry, correlate
        source = probe.entry((probe.ROOT / 'examples/inspector/preview.cpp').read_text('utf-8'))
        trial = entry(source, 'occluded', True)
        self.assertIn('after(tick.runtime, b, true, true, &occluder)', trial)
        self.assertEqual(trial.count('occluder.close(); pipes.close();'), 2)
        self.assertEqual(trial.count('return abort_trial();'), 2)
        self.assertNotIn('&occluder)', entry(source, 'covered'))
        self.assertEqual(trial.count('cx.open_window('), 1)
        rows = join(TWO, CALL)
        self.assertEqual(correlate('2 8 10 2', rows, True)['samples'], 2)
        self.assertEqual(rows[0]['occluder_checks'], 2)
        for bad in ('2 8 10', '2 8 10 0', '2 8 10 1', '2 8 10 02', '2 8 10 3'):
            self.assertRaises(ValueError, correlate, bad, rows, True)

    def test_layout_manifest_and_single_entry(self):
        from preview_layout_probe import instrument
        from preview_single_probe import entry
        app = Path(self.enterContext(TemporaryDirectory()))
        manifest = app / 'mcpp.toml'
        source = entry(probe.entry((probe.ROOT / 'examples/inspector/preview.cpp').read_text('utf-8')))
        for native in (True, False):
            original = '[build]\n' + ('sources = ["submit.cpp"]\n' if native else '')
            manifest.write_text(original, 'utf-8')
            self.assertRaises(ValueError, instrument, app, source, 'single', not native)
            self.assertEqual(manifest.read_text('utf-8'), original)
            result = instrument(app, source, 'single', native)
            self.assertLess(result.index('Win32DesktopTestLease'), result.index('Application::create()'))
            self.assertIn('after(tick.runtime, WindowRuntimeId{}, false, false)', result)
            self.assertNotIn('open_window(', result)
            self.assertEqual(tomllib.loads(manifest.read_text('utf-8'))['build']['sources'],
                             (['submit.cpp'] if native else []) + ['win32_desktop_test_support.cpp',
                              'preview_window_layout.cpp', 'preview_layout_checks.cpp', 'preview_occluder.cpp'])
            self.assertTrue((app / 'preview_occluder.cpp').is_file())
            self.assertRaises(ValueError, instrument, app, source, 'single', native)

    def test_window_check_failure_is_not_an_eof_or_a_valid_run(self):
        from preview_layout_probe import diagnose
        root = Path(self.enterContext(TemporaryDirectory()))
        for text, error in [('place 1 geometry', 'failed: place 1 geometry'), ('after 80 hit', 'failed: after 80 hit'),
                            ('before 2 overlap', 'failed: before 2 overlap'), ('before 2 unknown', 'disconnect'),
                            ('after 4 occluder', 'failed: after 4 occluder')]:
            (root / 'layout.failed').write_text(text, 'ascii')
            with self.assertRaisesRegex(RuntimeError, error), diagnose(root):
                raise RuntimeError('disconnect')

    def test_cli_refuses_unavailable_combinations(self):
        with (patch.object(cli, 'probe', return_value={}) as run,
              redirect_stderr(StringIO()), redirect_stdout(StringIO())):
            for platform, args in (('linux', ['--system', 'x11', '--layout', 'covered']),
                                   ('win32', ['--system', 'win32', '--layout', 'hidden']),
                                   ('win32', ['--system', 'win32', '--upper-edge']),
                                   ('win32', ['--system', 'win32', '--thread-cpu'])):
                with patch.object(sys, 'platform', platform), self.assertRaises(SystemExit) as error:
                    cli.main(args + ['--backend', 'vulkan'])
                self.assertEqual(error.exception.code, 2)
            run.assert_not_called()
            with patch.object(sys, 'platform', 'win32'):
                for layout in ('single', 'separated', 'covered', 'occluded'):
                    cli.main(['--system', 'win32', '--backend', 'dx12', '--layout', layout,
                              '--native-submit', '--thread-cpu', '--upper-edge'])
                    self.assertEqual(run.call_args.kwargs,
                                     dict(layout=layout, native_submit=True, thread_cpu=True, upper=True))


if __name__ == '__main__':
    unittest.main()
