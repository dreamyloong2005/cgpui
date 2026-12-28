"""Exercise the indexed AVI HTTP fixture without a socket, client or device."""
from http.client import parse_headers
from io import BytesIO
from pathlib import Path
import struct
import sys
from types import SimpleNamespace
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import media_avi_loopback as fixture
import media_range_loopback as loopback

ORIGIN = '127.0.0.1:52373'
MARKER = 'Range AVI HTTP: indexed seek, retry and EOS OK (loopback only)'
WINDOWS = ((0, 23), (24, 323), (445924, 446251), (401364, 445923),
           (89444, 154979), (89444, 154979), (324, 65859), (0, 23))


def request(index):
    first, last = WINDOWS[index]
    path = '/wrong.avi' if index == 7 else '/ok.avi'
    return (f'GET {path} HTTP/1.1\r\nHost: {ORIGIN}\r\nRange: bytes={first}-{last}\r\n'
            'If-Match: "fixture-1"\r\nAccept-Encoding: identity\r\nAccept: video/x-msvideo\r\n\r\n')


def exchange(server, text):
    # Drive the HTTP parser and writer in memory without TCPServer.__init__.
    handler = fixture.Handler.__new__(fixture.Handler)
    handler.server = server
    handler.rfile = BytesIO(text.encode('ascii'))
    handler.wfile = BytesIO()
    handler.raw_requestline = handler.rfile.readline()
    if handler.parse_request():
        handler.do_GET()
    handler.wfile.seek(0)
    return handler.wfile


class AviLoopbackTest(unittest.TestCase):
    def setUp(self):
        self.data = fixture.fixture()
        self.server = SimpleNamespace(authority=ORIGIN, data=self.data, received=0, failures=[])

    def test_ten_indexed_dib_pcm_pairs(self):
        data = self.data
        self.assertEqual(len(data), 446252)
        self.assertEqual(struct.unpack_from('<4sI4s', data), (b'RIFF', len(data) - 8, b'AVI '))
        self.assertEqual(struct.unpack_from('<II', data, 64), (128, 96))
        self.assertEqual(struct.unpack_from('<HHIIHH', data, 296), (1, 2, 48000, 192000, 4, 16))
        self.assertEqual(data[320:324], b'movi')
        self.assertEqual(struct.unpack_from('<4sI', data, 445924), (b'idx1', 320))
        for n in range(10):
            video = 324 + n * 44560
            audio = video + 8 + 128 * 96 * 3
            for k, (at, tag, size) in enumerate(((video, b'00db', 36864), (audio, b'01wb', 7680))):
                self.assertEqual(struct.unpack_from('<4sI', data, at), (tag, size))
                row = struct.unpack_from('<4sIII', data, 445932 + (2 * n + k) * 16)
                self.assertEqual(row, (tag, 16, at - 320, size))
            self.assertEqual(data[video + 8:audio], bytes((n + 1, 50, 100)) * (128 * 96))
            samples = data[audio + 8:audio + 8 + 7680]
            if not n:
                self.assertEqual(struct.unpack_from('<h', samples, 108 * 4)[0], 2048)
                self.assertEqual(struct.unpack_from('<h', samples, 114 * 4 + 2)[0], -1024)
            else:
                self.assertEqual(samples, bytes(7680))

    def test_indexed_reads_version_failure_retry_and_mime_rejection(self):
        self.assertEqual(fixture.MARKER, MARKER)
        for i, (first, last) in enumerate(WINDOWS):
            stream = exchange(self.server, request(i))
            self.assertTrue(stream.readline().startswith(b'HTTP/1.1 206 '))
            h = parse_headers(stream)
            self.assertEqual(h['Connection'], 'close')
            self.assertEqual(h['ETag'], '"fixture-2"' if i == 4 else '"fixture-1"')
            self.assertEqual(h['Content-Type'], 'audio/wav' if i == 7 else 'video/x-msvideo')
            self.assertEqual(h['Content-Length'], str(last - first + 1))
            self.assertEqual(h['Content-Range'], f'bytes {first}-{last}/446252')
            self.assertEqual(stream.read(), self.data[first:last + 1])
        result = SimpleNamespace(returncode=0, stdout=MARKER + '\n')
        loopback.verify(self.server, result, fixture.REQUESTS, fixture.MARKER)
        exchange(self.server, request(7))
        with self.assertRaises(ValueError):
            loopback.verify(self.server, result, fixture.REQUESTS, fixture.MARKER)

    def test_order_media_type_and_credentials(self):
        for invalid in (request(1), request(0).replace('GET', 'HEAD'),
                        request(0).replace('video/x-msvideo', 'audio/wav'),
                        request(0).replace('identity', 'gzip'), request(0).replace('fixture-1', 'fixture-2'),
                        request(0).replace('Host:', 'Cookie: secret\r\nHost:'),
                        request(0).replace('Host:', 'Authorization: secret\r\nHost:')):
            server = SimpleNamespace(authority=ORIGIN, data=self.data, received=0, failures=[])
            self.assertTrue(exchange(server, invalid).readline().startswith(b'HTTP/1.1 400 '))
            self.assertTrue(server.failures)

    def test_no_partial_or_other_probe_evidence(self):
        for count, log in ((7, MARKER), (8, MARKER + '\nSKIP:'), (8, MARKER + '\n' + MARKER),
                           (8, 'Range WAVE HTTP: seek, EOS, response rejection OK (loopback only)')):
            self.server.received = count
            with self.assertRaises(ValueError):
                loopback.verify(self.server, SimpleNamespace(returncode=0, stdout=log),
                                fixture.REQUESTS, fixture.MARKER)


if __name__ == '__main__':
    unittest.main()
