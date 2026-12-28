"""Run one MJPG AVI HTTP test against a private IPv4 loopback fixture."""
from io import BytesIO
from pathlib import Path
import sys

import media_range_loopback as loopback

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'dev'))
from media_tools.avi import write_mjpeg

MARKER = 'Range MJPEG HTTP: seek, retry, suspend and reauthorization with fake output OK (loopback only)'
CLIP = '/sync-mjpeg.avi'
METADATA = ((CLIP, 0, 23), (CLIP, 24, 323), (CLIP, 1209250, 1214057))
FRAME_25 = (CLIP, 201686, 267221)
REQUESTS = (
    *METADATA, (CLIP, 1201184, 1209249), FRAME_25, FRAME_25,
    *METADATA, FRAME_25, ('/wrong.avi', 0, 23),
    # Session open_at, then the same position under a new grant. A revoked
    # resume or a fresh open with the retired grant must issue no request.
    *METADATA, FRAME_25, *METADATA, FRAME_25,
)


def fixture():
    stream = BytesIO()
    write_mjpeg(stream)
    if stream.tell() != 1214058:
        raise ValueError('Unexpected MJPG fixture layout')
    return stream.getvalue()


class Handler(loopback.Handler):
    requests = REQUESTS
    content_type = 'video/x-msvideo'

    @classmethod
    def response(cls, index, data):
        reply = super().response(index, data)
        if index == 4:  # Fail the first frame-25 read, not the retry or fresh grant.
            reply.headers['ETag'] = '"fixture-2"'
            reply.rejection = True
        elif cls.requests[index][0] == '/wrong.avi':
            reply.headers['Content-Type'] = 'image/jpeg'  # A single picture is not AVI.
            reply.rejection = True
        return reply


def main(argv=None):
    return loopback.main(argv, __doc__, Handler, fixture, MARKER)


if __name__ == '__main__':
    sys.exit(main())
