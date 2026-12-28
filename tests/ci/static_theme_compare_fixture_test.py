"""Recompute synthetic R0 captures offline; never use a real desktop or child."""
from contextlib import contextmanager
import json
from pathlib import Path
import sys
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev.compare_static_theme import compare
from scripts.dev import measure_static_theme as driver
import static_theme_driver_fixture_test as launch


class ThemeCompare(unittest.TestCase):
    setUp = launch.ThemeLaunch.setUp
    emit = launch.ThemeLaunch.emit

    def capture(self):
        self.plain, self.observed = self.out / 'plain', self.out / 'observed'
        driver.record(self.exe, self.db, self.plain, 'dx12')
        driver.record(self.exe, self.db, self.observed, 'dx12', observed=True)
        self.child.reset_mock()
        self.host.reset_mock()
        self.child.side_effect = AssertionError('Offline comparison launched a child')
        self.host.side_effect = AssertionError('Offline comparison queried the desktop')

    def check(self):
        return compare(self.exe, self.db, self.plain, self.observed)

    @contextmanager
    def reject(self, *paths):
        originals = [path.read_bytes() for path in paths]
        try:
            yield
            with self.assertRaises(ValueError):
                self.check()
        finally:
            for path, data in zip(paths, originals, strict=True):
                path.write_bytes(data)

    def test_recompute_without_running_probe(self):
        self.capture()
        report = self.check()
        self.assertEqual(report['pairs'], 6)
        self.assertEqual(report['identity']['backend'], 'dx12')
        self.assertNotIn('observed', report['identity'])
        self.assertNotIn('admission', report)
        self.assertEqual(report['plain']['all']['interval_p95_ns']['equal'], 6)
        self.assertNotIn('render_p50_ns', report['plain']['odd'])
        self.assertEqual(report['observed']['odd']['render_p50_ns']['equal'], 6)
        for plain, observed in ((self.observed, self.plain), (self.plain, self.plain)):
            with self.assertRaises(ValueError):
                compare(self.exe, self.db, plain, observed)
        self.host.assert_not_called()
        self.child.assert_not_called()

    def test_admission_is_optional_and_uses_verified_logs(self):
        self.capture()
        def diagnostic():
            return compare(self.exe, self.db, self.plain, self.observed, admission=True)
        report = diagnostic()
        extra = report.pop('admission')
        self.assertEqual(report, self.check())
        for path in ('plain', 'observed'):
            group = extra[path]
            self.assertEqual(len(group['processes']), 12)
            row = group['processes'][0]
            self.assertEqual([row[k]['frames'] for k in ('one', 'two', 'more')], [1199, 0, 1])
            self.assertIsNone(row['two']['median'])
            self.assertIsNone(row['two_minus_one'])
            self.assertEqual(group['modes']['stable']['matched'], 0)
            self.assertIsNone(group['modes']['stable']['median_two_minus_one'])
        log = self.observed / '00-stable.log'
        log.write_bytes(log.read_bytes().replace(b'attempts=1', b'attempts=2'))
        with self.assertRaises(ValueError):
            diagnostic()
        self.host.assert_not_called()
        self.child.assert_not_called()

    def test_capture_integrity(self):
        self.capture()
        log = self.plain / '00-stable.log'
        inputs = self.observed / 'inputs.json'
        receipt = self.observed / '01-alternate.json'
        report = self.plain / 'report.json'
        with self.reject(log):
            log.write_bytes(log.read_bytes() + b'ignored by the frame parser\n')
        with self.reject(inputs):
            inputs.write_text(json.dumps(dict(json.loads(inputs.read_bytes()), backend='vulkan')))
        with self.reject(receipt):
            receipt.write_text(json.dumps(dict(json.loads(receipt.read_bytes()), exit=7)))
        with self.reject(receipt):
            receipt.write_bytes(b'{"exit":0,' + receipt.read_bytes()[1:])
        with self.reject(report):
            data = json.loads(report.read_bytes())
            data['summary']['paired']['metrics']['all']['interval_p95_ns']['equal'] = 5
            report.write_text(json.dumps(data))
        with self.reject(self.exe):
            self.exe.write_bytes(b'different executable')
        with self.reject(self.db):
            self.db.write_bytes(self.db.read_bytes() + b'\n')

    def test_rehashing_logs_cannot_preserve_stale_statistics(self):
        self.capture()
        log = self.observed / '00-stable.log'
        receipt = log.with_suffix('.json')
        report = self.observed / 'report.json'
        with self.reject(log, receipt, report):
            raw = log.read_bytes()
            self.assertIn(b'draws=3 ', raw)
            log.write_bytes(raw.replace(b'draws=3 ', b'draws=5 '))
            data = json.loads(report.read_bytes())
            data['evidence'][0]['raw'] = driver.identity(log)
            receipt.write_text(json.dumps(data['evidence'][0]))
            report.write_text(json.dumps(data))
        for status in (1, False):
            with self.subTest(status=status), self.reject(receipt, report):
                data = json.loads(report.read_bytes())
                data['evidence'][0]['exit'] = status
                receipt.write_text(json.dumps(data['evidence'][0]))
                report.write_text(json.dumps(data))

    def test_individually_valid_different_adapters(self):
        # Preserve the same vendor, software flag, backend and adapter name.
        original = launch.fixture

        def device(mode, observed):
            text = original(mode, observed)
            self.assertIn('luid=123 ', text)
            return text.replace('luid=123 ', 'luid=456 ') if observed else text

        with mock.patch.object(launch, 'fixture', side_effect=device):
            self.capture()
        with self.assertRaises(ValueError):
            self.check()


if __name__ == '__main__':
    unittest.main()
