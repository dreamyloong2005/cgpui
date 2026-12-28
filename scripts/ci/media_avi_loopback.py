"""Run one indexed Range AVI test binary against a private IPv4 loopback fixture."""
from io import BytesIO
from pathlib import Path
import sys

import media_range_loopback as loopback

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'dev'))
from media_tools.avi import write_avi

MARKER = 'Range AVI HTTP: indexed seek, retry and EOS OK (loopback only)'
REQUESTS = (
    ('/ok.avi', 0, 23), ('/ok.avi', 24, 323), ('/ok.avi', 445924, 446251),
    ('/ok.avi', 401364, 445923), ('/ok.avi', 89444, 154979), ('/ok.avi', 89444, 154979),
    ('/ok.avi', 324, 65859), ('/wrong.avi', 0, 23),
)


def fixture():
    stream = BytesIO()
    write_avi(stream, width=128, height=96, frames=10,
              video=lambda n: bytes((n + 1, 50, 100)) * (128 * 96))
    if stream.tell() != 446252:
        raise ValueError('Unexpected AVI fixture layout')
    return stream.getvalue()


class Handler(loopback.Handler):
    requests = REQUESTS
    content_type = 'video/x-msvideo'

    @classmethod
    def response(cls, index, data):
        reply = super().response(index, data)
        if index == 4:  # Only the first request for frame 2; the retry must succeed.
            reply.headers['ETag'] = '"fixture-2"'
            reply.rejection = True
        elif cls.requests[index][0] == '/wrong.avi':
            reply.headers['Content-Type'] = 'audio/wav'
            reply.rejection = True
        return reply


def main(argv=None):
    return loopback.main(argv, __doc__, Handler, fixture, MARKER)


if __name__ == '__main__':
    sys.exit(main())
