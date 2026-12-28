"""Windows cross-process launch timestamps and separation from in-app and teardown times."""
import ctypes
import os
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import svg_launch, svg_trace

TRACE = (b'svg-window-v1 svg dx12 0 123 42 400 240 1\tAdapter\r\n'
         b'100000000 100 12 3 24576 0\r\n')
MARKER = b'svg-window-qpc-v1 2300000 10000000\r\n'


class Clock:
    def __init__(self, ticks, frequencies):
        self.ticks = iter(ticks)
        self.frequencies = iter(frequencies)

    def QueryPerformanceCounter(self, value):
        ctypes.cast(value, ctypes.POINTER(ctypes.c_int64))[0] = next(self.ticks)
        return 1

    def QueryPerformanceFrequency(self, value):
        ctypes.cast(value, ctypes.POINTER(ctypes.c_int64))[0] = next(self.frequencies)
        return 1


def launch(ticks=(1_000_000, 5_000_000), frequencies=(10_000_000, 10_000_000)):
    with patch.object(svg_launch, '_clock', return_value=Clock(ticks, frequencies)):
        measurement = svg_launch.Launch()
    measurement.begin()
    measurement.end()
    return measurement


class LaunchTests(unittest.TestCase):
    def test_child_tick_includes_before_main_and_excludes_exit(self):
        for stop in (2_300_001, 5_000_000):
            raw, values = launch((1_000_000, stop)).decode(MARKER + TRACE)
            self.assertEqual(raw, TRACE)
            _, inner = svg_trace.parse(raw, 'svg', 'dx12', 'start')
            self.assertEqual(inner['first_present_ns'], 100_000_000)
            self.assertEqual(values, dict(qpc_begin=1_000_000, qpc_present=2_300_000, qpc_end=stop,
                                          qpc_frequency=10_000_000, launch_to_present_ns=130_000_000))

    def test_keep_counter_precision_before_subtracting_and_rounding(self):
        base = 2 ** 60
        marker = f'svg-window-qpc-v1 {base + 2} 3\n'.encode()
        _, values = launch((base, base + 10), (3, 3)).decode(marker + TRACE)
        self.assertEqual(values['launch_to_present_ns'], 666_666_667)

    def test_reject_missing_repeated_malformed_or_stale_markers(self):
        counter = launch()
        for bad in (TRACE, MARKER, MARKER + MARKER + TRACE, MARKER + TRACE + MARKER,
                    MARKER.replace(b'v1', b'v2') + TRACE, MARKER.replace(b'\r', b' ') + TRACE,
                    MARKER.replace(b'10000000', b'1000000') + TRACE):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                counter.decode(bad)
        for tick in (b'1000000', b'5000000', b'-2', b'0', b'NaN', b'9000000', b'9223372036854775808'):
            with self.subTest(tick=tick), self.assertRaises(ValueError):
                counter.decode(MARKER.replace(b'2300000', tick) + TRACE)

    def test_reject_invalid_or_changed_parent_clock(self):
        for ticks, frequencies in [((1, 1), (3, 3)), ((2, 1), (3, 3)), ((0, 2), (3, 3)),
                                   ((1, 2), (0, 0)), ((1, 2), (3, 4))]:
            with self.subTest(ticks=ticks, frequencies=frequencies), self.assertRaises(ValueError):
                launch(ticks, frequencies)
        with self.assertRaises(ValueError):
            launch().begin()
        with patch.object(svg_launch, '_clock', return_value=Clock([], [3])), self.assertRaises(ValueError):
            svg_launch.Launch().decode(MARKER + TRACE)

    @unittest.skipUnless(os.name == 'nt', 'Requires native Windows QPC')
    def test_native_windows_child_uses_the_same_clock(self):
        import subprocess
        child = (
            'import ctypes as c; t=c.c_int64(); f=c.c_int64(); k=c.windll.kernel32; '
            'k.QueryPerformanceCounter(c.byref(t)); k.QueryPerformanceFrequency(c.byref(f)); '
            'print("svg-window-qpc-v1", t.value, f.value)'
        )
        timer = svg_launch.Launch()
        timer.begin()
        marker = subprocess.check_output([sys.executable, '-B', '-c', child], timeout=30)
        timer.end()
        raw, row = timer.decode(marker + TRACE)
        self.assertEqual(raw, TRACE)
        self.assertGreater(row['launch_to_present_ns'], 0)


if __name__ == '__main__':
    unittest.main()
