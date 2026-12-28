"""Negative probes require both EOF and a voluntary, error-specific exit."""
from io import BytesIO
from pathlib import Path
from subprocess import TimeoutExpired
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
from preview_disconnect_probe import expect_disconnect


def child(data=b'', status=4):
    return SimpleNamespace(_process=Mock(wait=Mock(return_value=status)),
                           _reader=BytesIO(data), _writer=BytesIO())


class DisconnectTests(unittest.TestCase):
    def test_distinguish_truncated_and_rejected_packets(self):
        for packet in (b'half', b'x'*513 + b'\n'):
            peer = child()
            with patch('preview_disconnect_probe.monotonic', side_effect=[0, .03, .06, .2]):
                result = expect_disconnect(peer, packet)
            self.assertEqual(result, dict(eof_ms=60, exit_ms=200, status=4))
            self.assertEqual(peer._writer.closed, packet == b'half')
            peer._process.wait.assert_called_once_with(timeout=4.94)

    def test_error_is_not_proof_of_disconnect(self):
        for peer in (child(status=0), child(status=3), child(b'private')):
            with self.assertRaises(RuntimeError) as error:
                expect_disconnect(peer, b'invalid\n')
            self.assertNotIn('private', str(error.exception))
        peer = child()
        peer._process.wait.side_effect = TimeoutExpired('preview', 4.5)
        with self.assertRaises(TimeoutError):
            expect_disconnect(peer, b'invalid\n')
        with patch('preview_disconnect_probe.monotonic', side_effect=[0, .1, 1.01]):
            with self.assertRaisesRegex(RuntimeError, 'EOF'):
                expect_disconnect(child(), b'invalid\n')
        with patch('preview_disconnect_probe.monotonic', side_effect=[0, .03, .06, 5.01]):
            with self.assertRaisesRegex(TimeoutError, 'teardown'):
                expect_disconnect(child(), b'invalid\n')
