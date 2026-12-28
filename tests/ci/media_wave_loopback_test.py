"""Test the Range WAVE fixture and its evidence checks without opening sockets."""
from email.message import Message
from io import BytesIO
from pathlib import Path
import struct
import sys
from types import SimpleNamespace
import unittest
import wave

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import media_wave_loopback as fixture
import media_range_loopback as loopback


class WaveLoopbackTest(unittest.TestCase):
    def test_pcm_and_expected_ranges(self):
        data = fixture.fixture()
        self.assertEqual(len(data), 160044)
        with wave.open(BytesIO(data), 'rb') as wav:
            self.assertEqual(wav.getparams()[:5], (1, 2, 8000, 80000, 'NONE'))
            wav.setpos(64000)
            samples = struct.unpack('<16000h', wav.readframes(16000))
        self.assertEqual(samples, tuple(i % 32768 for i in range(64000, 80000)))
        self.assertEqual(fixture.REQUESTS[:3], (('/ok.wav', 0, 43), ('/ok.wav', 44, 65579),
                                                ('/ok.wav', 128044, len(data) - 1)))
        self.assertEqual(len(fixture.REQUESTS), 9)

    def test_request_must_match_exactly(self):
        origin = '127.0.0.1:52373'
        h = Message()
        h['Host'] = origin
        h['Range'] = 'bytes=44-65579'
        h['If-Match'] = '"fixture-1"'
        h['Accept-Encoding'] = 'identity'
        h['Accept'] = 'audio/wav'
        request = SimpleNamespace(server=SimpleNamespace(authority=origin), headers=h,
                                  content_type=fixture.Handler.content_type,
                                  requestline='GET /ok.wav HTTP/1.1')
        matches = fixture.Handler.matches
        self.assertTrue(matches(request, *fixture.REQUESTS[1]))
        for candidate in (fixture.REQUESTS[0], fixture.REQUESTS[2], ('/changed.wav', 44, 65579)):
            self.assertFalse(matches(request, *candidate))
        for name, value in [('Cookie', 'x'), ('Authorization', 'x'), ('Proxy-Authorization', 'x'),
                            ('Transfer-Encoding', 'chunked'), ('Content-Length', '1'),
                            ('If-Match', h['If-Match']), ('Range', h['Range'])]:
            with self.subTest(name=name):
                old = h.get(name)
                h[name] = value
                self.assertFalse(matches(request, *fixture.REQUESTS[1]))
                del h[name]
                if old is not None:
                    h[name] = old

    def test_six_independent_faults(self):
        data = fixture.fixture()
        replies = [fixture.Handler.response(i, data) for i in range(9)]
        self.assertEqual([r.status for r in replies], [206] * 3 + [302, 200] + [206] * 4)
        self.assertEqual([r.rejection for r in replies], [False] * 3 + [True] * 6)
        self.assertEqual(replies[3].headers['Location'], '/ok.wav')
        self.assertEqual(replies[4].body, data)
        self.assertEqual(replies[5].headers['ETag'], '"fixture-2"')
        self.assertEqual(replies[6].headers['Content-Encoding'], 'gzip')
        self.assertEqual(replies[7].headers['Content-Range'], 'bytes 1-44/160044')
        self.assertEqual(replies[8].headers['Content-Length'], '44')
        self.assertEqual(replies[8].body, data[:43])

    def test_offline_denial_or_partial_run_cannot_satisfy_loopback(self):
        def verify(server, result):
            loopback.verify(server, result, fixture.REQUESTS, fixture.MARKER)

        ok = fixture.MARKER + '\n'
        server = SimpleNamespace(received=9, failures=[])
        result = SimpleNamespace(returncode=0, stdout=ok)
        verify(server, result)
        for bad in ('', 'Range WAVE HTTP: denial and cancellation OK (offline only)', ok * 2, ok + 'SKIP:'):
            with self.assertRaises(ValueError):
                verify(server, SimpleNamespace(returncode=0, stdout=bad))
        with self.assertRaises(ValueError):
            verify(server, SimpleNamespace(returncode=1, stdout=ok))
        for count, failures in [(8, []), (10, []), (9, ['unexpected headers'])]:
            with self.assertRaises(ValueError):
                verify(SimpleNamespace(received=count, failures=failures), result)


if __name__ == '__main__':
    unittest.main()
