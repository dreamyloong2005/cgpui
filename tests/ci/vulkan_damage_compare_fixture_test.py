"""Replay synthetic AB/BA pairs from disk, not hardware evidence."""
from contextlib import redirect_stdout
from io import StringIO
import json
import unittest

from vulkan_damage_driver_fixture_test import DamageCampaign, driver
from scripts.dev.compare_vulkan_damage import compare


class CompareDamage(DamageCampaign):
    def setUp(self):
        super().setUp()
        self.include_plain()
        self.control = self.output.with_name('control')

    def campaigns(self, change=None):
        with redirect_stdout(StringIO()):
            self.record()
            if change:
                change()
            driver.record(self.exe, self.db, self.control, 6, untraced=True)

    def replay(self):
        self.child.reset_mock()
        try:
            return compare(self.exe, self.db, self.output, self.control)
        finally:
            self.child.assert_not_called()

    def test_recompute_and_keep_results_separate(self):
        self.campaigns()
        report = self.replay()
        self.assertEqual(report['pairs'], 6)
        self.assertEqual(report['plain']['full_frames'], [1] * 6)
        self.assertEqual(report['profiled']['full_frames'], [0] * 6)
        self.assertIn('driver', report['profiled_identity'])
        self.assertNotIn('driver', report['plain_identity'])
        self.assertNotIn('gpu_p50_ns', report['plain']['return_deltas'])
        self.assertEqual(report['profiled']['return_deltas']['wall_p95_ns']['equal'], 6)
        with self.assertRaises(ValueError):
            compare(self.exe, self.db, self.control, self.output)

    def test_windows_driver_noise_but_not_bad_digits(self):
        def localized(args, **kwargs):
            kwargs['stdout'].write(b'info: \xd6\xd0\r\n')
            return self.emit(args, **kwargs)
        self.child.side_effect = localized
        self.campaigns()
        self.assertEqual(self.replay()['pairs'], 6)
        path = self.output / '00-verify.log'
        path.write_bytes(path.read_bytes().replace(b'luid=23', b'luid=2\xff3'))
        with self.assertRaisesRegex(ValueError, 'Invalid luid'):
            driver.read_run(path, 'verify', False)

    def test_reject_changed_records(self):
        self.campaigns()
        for path in (self.exe, self.db, self.output / '00-verify.log', self.control / '11-plain-partial.log',
                     self.control / 'inputs.json', self.control / '01-plain-full.json', self.output / 'report.json'):
            original = path.read_bytes()
            if path.suffix == '.json' and path != self.db:
                data = json.loads(original)
                if 'summary' in data:
                    data['summary']['paired']['pairs'] = 7
                elif 'exit' in data:
                    data['exit'] = False
                else:
                    data['order'].reverse()
                path.write_text(json.dumps(data))
            else:
                path.write_bytes(original + b' ')
            with self.subTest(file=path.name), self.assertRaises(ValueError):
                self.replay()
            path.write_bytes(original)

    def test_two_valid_campaigns_but_different_desktops(self):
        self.campaigns(lambda: setattr(self.host, 'return_value', dict(self.desktop, power_scheme='other')))
        with self.assertRaisesRegex(ValueError, 'host'):
            self.replay()

    def test_two_valid_campaigns_but_different_adapters(self):
        def change():
            self.logs = {key: value.replace('luid=23', 'luid=24') for key, value in self.logs.items()}
        self.campaigns(change)
        with self.assertRaisesRegex(ValueError, 'luid'):
            self.replay()


if __name__ == '__main__':
    unittest.main()
