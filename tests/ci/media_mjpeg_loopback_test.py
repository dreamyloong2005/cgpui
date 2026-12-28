"""Check MJPG HTTP byte windows and fresh-grant evidence without any sockets."""
from http.client import parse_headers
from io import BytesIO
from pathlib import Path
from struct import unpack_from
import sys
from types import SimpleNamespace
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import media_mjpeg_loopback as fixture
import media_range_loopback as loopback

MARKER = 'Range MJPEG HTTP: seek, retry, suspend and reauthorization with fake output OK (loopback only)'
ORIGIN = '127.0.0.1:58470'
SESSION = ((0, 23), (24, 323), (1209250, 1214057), (201686, 267221))
WINDOWS = ((0, 23), (24, 323), (1209250, 1214057), (1201184, 1209249), (201686, 267221),
           (201686, 267221), (0, 23), (24, 323), (1209250, 1214057), (201686, 267221), (0, 23),
           *SESSION, *SESSION)


class MjpegLoopbackTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = fixture.fixture()

    def test_windows_cover_indexed_jpeg_and_pcm(self):
        data = self.data
        self.assertEqual(len(data), 1214058)
        self.assertEqual(unpack_from('<4sI4s', data), (b'RIFF', len(data) - 8, b'AVI '))
        self.assertEqual(data[108:116] + data[188:192], b'vidsMJPGMJPG')
        self.assertEqual(data[320:324], b'movi')
        self.assertEqual(unpack_from('<4sI', data, 1209250), (b'idx1', 4800))
        for n, window in ((149, 3), (25, 4), (26, 9)):
            row = 1209258 + n * 32
            tag, flags, offset, length = unpack_from('<4sIII', data, row)
            self.assertEqual((tag, flags), (b'00dc', 16))
            video = 320 + offset
            audio = video + 8 + length + length % 2
            self.assertEqual(unpack_from('<4sI', data, video), (tag, length))
            jpeg = data[video + 8:video + 8 + length]
            self.assertEqual(jpeg[:2] + jpeg[-2:], b'\xff\xd8\xff\xd9')
            self.assertEqual(unpack_from('<4sIII', data, row + 16), (b'01wb', 16, audio - 320, 7680))
            self.assertEqual(unpack_from('<4sI', data, audio), (b'01wb', 7680))
            first, last = WINDOWS[window]
            if n == 26:
                self.assertGreater(video, first)  # Still in the frame-25 window.
            else:
                self.assertEqual(video, first)
            self.assertLessEqual(audio + 8 + 7680, last + 1)
            pcm = data[audio + 8:audio + 8 + 7680]
            if n == 25:
                self.assertEqual(unpack_from('<h', pcm, 108 * 4)[0], 2048)
                self.assertEqual(unpack_from('<h', pcm, 114 * 4 + 2)[0], -1024)
                self.assertEqual(unpack_from('<h', pcm, 132 * 4)[0], -2048)
                mixed = unpack_from('<50h', pcm, 108 * 4)
                self.assertEqual((min(mixed), max(mixed)), (-2048, 2048))
            else:
                self.assertEqual(pcm, bytes(7680))

    def test_fresh_metadata_stale_window_retry_and_mime(self):
        self.assertEqual(len(fixture.REQUESTS), 19)
        for i, (first, last) in enumerate(WINDOWS):
            path = '/wrong.avi' if i == 10 else '/sync-mjpeg.avi'
            self.assertEqual(fixture.REQUESTS[i], (path, first, last))
            response = fixture.Handler.response(i, self.data)
            self.assertEqual(response.status, 206)
            self.assertEqual(response.rejection, i in (4, 10))
            self.assertEqual(response.headers['Content-Range'], f'bytes {first}-{last}/1214058')
            self.assertEqual(response.headers['ETag'], '"fixture-2"' if i == 4 else '"fixture-1"')
            self.assertEqual(response.headers['Content-Type'], 'image/jpeg' if i == 10 else 'video/x-msvideo')
            self.assertEqual(response.headers['Content-Length'], str(last - first + 1))
            self.assertEqual(response.body, self.data[first:last + 1])

    def test_renewal_requires_same_version_and_avi_mime(self):
        handler = fixture.Handler.__new__(fixture.Handler)
        handler.server = SimpleNamespace(authority=ORIGIN)
        handler.requestline = 'GET /sync-mjpeg.avi HTTP/1.1'
        headers = (f'Host: {ORIGIN}\r\nRange: bytes=201686-267221\r\nIf-Match: "fixture-1"\r\n'
                   'Accept-Encoding: identity\r\nAccept: video/x-msvideo\r\n\r\n')
        for value in (headers, headers.replace('video/x-msvideo', 'image/jpeg'),
                      headers.replace('fixture-1', 'fixture-2'), headers.replace('201686', '0'),
                      'Cookie: unused\r\n' + headers):
            handler.headers = parse_headers(BytesIO(value.encode('ascii')))
            self.assertEqual(handler.matches(*fixture.REQUESTS[9]), value == headers)

    def test_session_reopens_at_frame_25_without_reading_from_zero(self):
        self.assertEqual(fixture.REQUESTS[11:15], fixture.REQUESTS[15:19])
        self.assertEqual(fixture.REQUESTS[14], fixture.REQUESTS[4])
        # The captured window must include playback crossing into frame 26
        # and enough data for the six-picture lookahead.
        for frame in range(25, 32):
            _, first, last = fixture.REQUESTS[18]
            _, _, video, _ = unpack_from('<4sIII', self.data, 1209258 + frame * 32)
            _, _, pcm, length = unpack_from('<4sIII', self.data, 1209274 + frame * 32)
            self.assertGreaterEqual(320 + video, first)
            self.assertLessEqual(320 + pcm + 8 + length, last + 1)

    def test_no_partial_or_other_probe_evidence(self):
        self.assertEqual(fixture.MARKER, MARKER)
        server = SimpleNamespace(received=19, failures=[])
        result = SimpleNamespace(returncode=0, stdout=MARKER + '\n')
        loopback.verify(server, result, fixture.REQUESTS, fixture.MARKER)
        for count, log in ((11, MARKER), (15, MARKER), (18, MARKER), (20, MARKER),
                           (19, MARKER + '\nSKIP:'), (19, MARKER + '\n' + MARKER),
                           (19, 'Range MJPEG HTTP: seek, retry and reauthorization OK (loopback only)'),
                           (19, 'Range AVI HTTP: indexed seek, retry and EOS OK (loopback only)')):
            server.received = count
            result.stdout = log
            with self.assertRaises(ValueError):
                loopback.verify(server, result, fixture.REQUESTS, fixture.MARKER)


if __name__ == '__main__':
    unittest.main()
