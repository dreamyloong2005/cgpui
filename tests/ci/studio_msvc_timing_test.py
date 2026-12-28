"""Synthetic Windows timing traces exercise scheduling and rejection, not performance."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_msvc_runtime_test import PROBE
from studio_windows_test import trace
from size_tools import studio_msvc_timing as timing
from size_tools.svg_targets import targets


class TimingTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.profiles = timing.PROFILES
        self.programs = {n: {} for n in targets(True)[1]}
        for p in self.profiles:
            (self.root / p).mkdir()
            for n, rows in self.programs.items():
                path = self.root / p / (n + '.exe')
                path.write_bytes((p + n).encode())
                rows[p] = dict(exe_sha256=timing.digest(path))
        cases = {}
        for backend in ('dx12', 'vulkan'):
            (self.root / backend).mkdir()
            raw = trace('start').replace(b'dx12', backend.encode())
            device, _ = timing.svg_native.parse(raw, 'svg', backend, 'start')
            cases[backend] = dict(device=device)
        media = self.root / 'movie'
        media.write_bytes(b'initial')
        self.inputs = dict(CGPUI_MEDIA_FILE=str(media), CGPUI_TEST_AUDIO='1')
        self.playback = dict(cases=cases, fixture_sha256=timing.runtime.hashes(self.inputs))
        self.desktop = dict(remote=False, session='unlocked', ac_line=1)
        self.sessions = self.enterContext(patch.object(timing, 'session', return_value=self.desktop))
        self.host = dict(cpu_model='cpu', power_scheme='plan', video_controllers=[{'name': 'test'}])
        self.devices = self.enterContext(patch.object(timing.windows, 'devices', return_value=self.host))
        self.enterContext(patch.object(timing.svg_native, 'fixtures', return_value=self.inputs))
        self.launch = self.enterContext(patch.object(timing, 'Launch'))
        self.execute = self.enterContext(patch.object(timing.svg_native, 'execute', side_effect=self.run_one))
        self.enterContext(patch('builtins.print'))
        self.mutate = lambda exe, log: None

    def run_one(self, exe, log, args, env=None, timeout=60, launch=None):
        backend = args[0]
        log.with_suffix('.err').touch()
        if exe.stem == timing.STUDIO:
            self.assertEqual(args, [backend, '--system', 'win32'])
            self.assertEqual(env, dict(self.inputs, CGPUI_RENDERER=backend))
            self.assertIsNone(launch)
            log.write_text(PROBE.format(backend=backend), 'utf8')
        else:
            self.assertEqual(args, [backend, 'start'])
            self.assertIsNone(env)
            workload = 'svg' if 'svg' in exe.stem else 'bitmap'
            raw = trace('start', workload).replace(b'dx12', backend.encode())
            value = 210 if exe.parent.name == 'ship-gw' else 211 if exe.parent.name == 'ship-size' else 200
            if log.name.startswith('0000-'):
                value = 980
            log.write_bytes(b'marker' + raw)
            launch.decode.return_value = raw, dict(launch_to_present_ns=value)
        self.mutate(exe, log)
        return 1000

    def measure(self):
        return timing.measure(self.root, self.programs, self.playback, 'quick')

    def test_balanced_rotations_and_exact_review_threshold(self):
        result = self.measure()
        self.assertEqual(self.execute.call_count, 2 * 3 * 5 * 4)
        self.assertTrue(result['short_run'])
        self.assertFalse(result['physical_input'] or result['release_accepted'])
        for trials in result['cases'].values():
            for workload in ('bitmap', 'svg'):
                item = trials[workload]
                self.assertEqual([r['variant'] for r in item['runs'][4::4]], list(self.profiles))
                self.assertEqual(item['review'], ['ship-size.launch_to_present_ns'])
                candidate = item['variants']['ship-gw']['launch_to_present_ns']
                self.assertEqual((candidate['p95'], candidate['higher'], candidate['paired_median_delta']),
                                 (210, 4, 10))
            scenario = trials['studio']['variants']['release']
            self.assertEqual(scenario['field_ready_ms']['p95'], 98.2)
            self.assertNotIn('launch_to_present_ns', scenario)

    def test_refuse_unverified_desktop_before_launch(self):
        for change in (dict(ac_line=0), dict(remote=True), dict(session='locked'), dict(session='unknown')):
            self.sessions.return_value = self.desktop | change
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.measure()
        self.execute.assert_not_called()

    def test_lock_stops_next_launch(self):
        self.sessions.side_effect = [self.desktop, self.desktop, dict(self.desktop, session='locked')]
        with self.assertRaisesRegex(ValueError, 'Changed session'):
            self.measure()
        self.execute.assert_called_once()

    def test_stale_fixtures_or_changed_program_not_replayed(self):
        (self.root / 'movie').write_bytes(b'new')
        with self.assertRaisesRegex(ValueError, 'Studio inputs'):
            self.measure()
        (self.root / 'release/lab_studio_probe.exe').write_bytes(b'new')
        with self.assertRaisesRegex(ValueError, 'staged image'):
            self.measure()
        self.execute.assert_not_called()

    def test_diagnostics_fail_even_on_good_exit(self):
        self.mutate = lambda exe, log: log.with_suffix('.err').write_bytes(b'warning')
        with self.assertRaisesRegex(ValueError, 'diagnostics'):
            self.measure()
        self.execute.assert_called_once()

    def test_cross_backend_or_short_process_interval_fails(self):
        self.playback['cases']['dx12']['device']['luid'] += 1
        with self.assertRaisesRegex(ValueError, 'image device'):
            self.measure()
        self.execute.assert_called_once()

    def test_host_change_ends_after_one_backend(self):
        self.devices.side_effect = [self.host, dict(self.host, power_scheme='changed')]
        with self.assertRaisesRegex(ValueError, 'host configuration'):
            self.measure()
        self.assertEqual(self.execute.call_count, 60)


if __name__ == '__main__':
    unittest.main()
