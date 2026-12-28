"""Session evidence for Win32 transfer pairs, without opening a window."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from chart_transfer_fixture_test import report
from scripts.dev import compare_chart_transfer as cli


class WindowsSessionTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.a, self.b = [Path(folder.name) / name for name in ("before", "after")]
        self.a.write_bytes(b"a")
        self.b.write_bytes(b"b")
        self.ready = dict(session="unlocked", remote=False, ac_line=1)
        self.run = self.mock_call(cli.subprocess, "check_output")
        self.run.return_value = report(backend="dx12", system="win32")
        self.session = self.mock_call(cli, "session")

    def mock_call(self, obj, name):
        mock = patch.object(obj, name, create=True)
        self.addCleanup(mock.stop)
        return mock.start()

    def collect(self):
        return cli.collect(self.a, self.b, 2, "dx12", "win32", "full")

    def test_locked_remote_unknown_or_missing_power_rejected_before_launch(self):
        for change in (dict(session="locked"), dict(session="unknown"), dict(remote=True),
                       dict(ac_line=None), dict(ac_line=255)):
            self.session.return_value = self.ready | change
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.collect()
        self.run.assert_not_called()

    def test_no_mixed_warmup_or_last_sample(self):
        for i, change in ((1, dict(ac_line=0)), (4, dict(remote=True)), (11, dict(session="locked"))):
            self.session.side_effect = [self.ready] * i + [self.ready | change]
            self.run.reset_mock()
            with self.subTest(i=i), self.assertRaises(ValueError):
                self.collect()
            self.assertEqual(self.run.call_count, (i + 1) // 2)

    def test_records_conditions_and_sampling_count(self):
        self.session.return_value = self.ready
        result = self.collect()
        self.assertEqual(result["win32_session"], self.ready | dict(samples=12))
        self.assertEqual(self.session.call_count, 12)
        self.assertEqual(self.run.call_count, 6)

    def test_other_platforms_do_not_claim_win32_observations(self):
        self.run.return_value = report()
        result = cli.collect(self.a, self.b, 2, "vulkan", "wayland", "full")
        self.assertNotIn("win32_session", result)
        self.session.assert_not_called()


if __name__ == "__main__":
    unittest.main()
