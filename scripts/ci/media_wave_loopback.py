"""Run one Range WAVE test binary against a private IPv4 loopback fixture."""
import struct
import sys

import media_range_loopback as loopback

MARKER = 'Range WAVE HTTP: seek, EOS, response rejection OK (loopback only)'
REQUESTS = (
    ('/ok.wav', 0, 43), ('/ok.wav', 44, 65579), ('/ok.wav', 128044, 160043),
    ('/redirect.wav', 0, 43), ('/whole.wav', 0, 43), ('/changed.wav', 0, 43),
    ('/encoded.wav', 0, 43), ('/wrong.wav', 0, 43), ('/short.wav', 0, 43),
)


def fixture():
    pcm = b''.join(struct.pack('<h', i % 32768) for i in range(80000))
    header = struct.pack('<4sI8sIHHIIHH4sI', b'RIFF', 36 + len(pcm), b'WAVEfmt ', 16,
                         1, 1, 8000, 16000, 2, 16, b'data', len(pcm))
    return header + pcm


class Handler(loopback.Handler):
    requests = REQUESTS
    content_type = 'audio/wav'

    @classmethod
    def response(cls, index, data):
        path = cls.requests[index][0]
        reply = super().response(index, data)
        reply.rejection = path != '/ok.wav'
        if path == '/redirect.wav':
            headers = {'Location': '/ok.wav', 'Content-Length': '0', 'Content-Type': cls.content_type}
            return loopback.Response(302, headers, b'', rejection=True)
        if path == '/whole.wav':
            headers = {'ETag': loopback.ETAG, 'Content-Length': str(len(data)), 'Content-Type': cls.content_type}
            return loopback.Response(200, headers, data, rejection=True)
        if path == '/changed.wav':
            reply.headers['ETag'] = '"fixture-2"'
        elif path == '/encoded.wav':
            reply.headers['Content-Encoding'] = 'gzip'
        elif path == '/wrong.wav':
            reply.headers['Content-Range'] = f'bytes 1-44/{len(data)}'
        elif path == '/short.wav':
            reply.body = reply.body[:-1]  # Retain the declared length to exercise truncation.
        return reply


def main(argv=None):
    return loopback.main(argv, __doc__, Handler, fixture, MARKER)


if __name__ == '__main__':
    sys.exit(main())
