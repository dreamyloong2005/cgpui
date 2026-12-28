"""Native SVG window trace, readback, measurement isolation and failure cases."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import svg_windows
from size_tools import svg_native as native
from size_tools.svg_trace import parse, readback


def trace(mode='steady', workload='svg', scale=1):
    header = f'svg-window-v1 {workload} dx12 0 123 42 400 240 {scale}\tAdapter'
    states = {'pixels': [0, 0, 1, 0], 'start': [0], 'steady': [0, 1, 0, 1, 0]}[mode]
    return ('\n'.join([header, *(f'{100 + i * i} {40 + i} 12 3 {24576 if i == states.index(s) else 0} {s}'
                                for i, s in enumerate(states))]) + '\n').encode()


def pixels(alternate):
    left = 176 if alternate else 128
    colors = ('0000ffff', '00ff00ff') if alternate else ('ff0000ff', '0000ffff')
    black = bytes.fromhex('000000ff')
    line = black * left + b''.join(bytes.fromhex(color) * 48 for color in colors) + black * (304 - left)
    return black * (400 * 88) + line * 64 + black * (400 * 88)


class WindowTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()

    def test_exclude_first_frame_and_warmup_not_previous_interval(self):
        device, row = parse(trace(), 'svg', 'dx12', 'steady', 2, 2)
        self.assertFalse(device['software'])
        self.assertEqual(row['interval_ns'], [5, 7])
        self.assertEqual(row['first_present_ns'], 100)
        self.assertEqual(row['paint_ns'], [12, 12])
        self.assertEqual(row['frame_ns'], [43, 44])
        self.assertEqual(row['upload_bytes'], [0, 0])
        self.assertEqual(row['total_upload_bytes'], 49152)
        for mode in ('pixels', 'start'):
            self.assertNotIn('interval_ns', parse(trace(mode), 'svg', 'dx12', mode)[1])

    def test_reject_dropped_duplicated_or_contaminated_frames(self):
        for before, after in [(b'dx12', b'vulkan'), (b'svg dx12', b'bitmap dx12'), (b' 240 ', b' 241 '),
                              (b'24576 1', b'24576 0'), (b'24576 1', b'0 1'), (b'3 0 0', b'3 24576 0'),
                              (b'101 41', b'100 41'), (b'101 41', b'101 2'), (b'12 3', b'-1 3')]:
            with self.subTest(before=before, after=after), self.assertRaises(ValueError):
                parse(trace().replace(before, after), 'svg', 'dx12', 'steady', 1, 3)
        for data in (trace() + b'1 2 3\n', trace(scale='nan'), trace()[:-18]):
            with self.assertRaises(ValueError):
                parse(data, 'svg', 'dx12', 'steady', 1, 3)

    def test_control_patches_and_cached_frame_hash(self):
        device, _ = parse(trace('pixels'), 'svg', 'dx12', 'pixels')
        for i in range(3):
            (self.root / f'{i}.rgba').write_bytes(pixels(i == 1))
        result = readback(self.root, device)
        self.assertEqual(result['rgba_sha256'][0], result['rgba_sha256'][2])
        for wrong in (b'', pixels(True), b'x' + pixels(False)[1:]):
            (self.root / '2.rgba').write_bytes(wrong)
            with self.assertRaises(ValueError):
                readback(self.root, device)

    def test_reject_mismatch_even_outside_control_patches(self):
        def fake(binary, log, args):
            log.write_bytes(trace('pixels', 'svg' if 'svg' in binary.name else 'bitmap'))
            raw = args[2]
            raw.mkdir()
            for i in range(3):
                content = pixels(i == 1)
                if 'svg' in binary.name:
                    content = b'x' + content[1:]
                (raw / f'{i}.rgba').write_bytes(content)
        with patch.object(native, 'execute', side_effect=fake), self.assertRaisesRegex(ValueError, 'Pixel mismatch'):
            native.measure(self.root, 'dx12', True, lambda: None)

    def test_no_report_when_host_changes(self):
        folder = self.root / 'run'
        with (patch.object(svg_windows.svg_stage, 'stage', return_value={'programs': {}}),
              patch.object(svg_windows, 'environment', side_effect=[dict(ac_line=0), dict(ac_line=1)]),
              patch.object(native, 'measure', side_effect=lambda root, backend, short, check_session:
                           (root / backend).mkdir() or {}), self.assertRaisesRegex(ValueError, 'power')):
            svg_windows.run(folder, ['dx12'], True, False, None)
        self.assertTrue((folder / 'environment.json').exists())
        self.assertFalse((folder / 'report.json').exists())

    def test_no_second_process_after_desktop_lock(self):
        folder = self.root / 'run'
        with (patch.object(svg_windows.svg_stage, 'stage', return_value={'programs': {}}),
              patch.object(svg_windows, 'environment', return_value=dict(session='unlocked')),
              patch.object(svg_windows, 'session', side_effect=[dict(session='unlocked'), dict(session='locked')]),
              patch.object(native, 'execute') as execute, self.assertRaisesRegex(ValueError, 'session')):
            svg_windows.run(folder, ['dx12'], True, False, None)
        execute.assert_called_once()
        self.assertFalse((folder / 'report.json').exists())

    def test_full_schedule(self):
        full = list(native.sequence(False))
        self.assertEqual(len(full), 70)
        self.assertEqual(full[58:62], [('start', 30, 'archive'), ('start', 30, 'release'),
                                       ('steady', 1, 'release'), ('steady', 1, 'archive')])
        self.assertEqual(len(list(native.sequence(True))), 8)


if __name__ == '__main__':
    unittest.main()
