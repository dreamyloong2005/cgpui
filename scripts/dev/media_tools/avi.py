"""AVI 1.0 writer for the media.sync DIB or MJPG + PCM fixtures, not a general muxer."""

from struct import pack
from typing import BinaryIO, Callable

from .content import AUDIO_RATE, FPS, FRAME_COUNT, HEIGHT, WIDTH, dib, pcm

BLOCK_ALIGN = 4  # PCM16 stereo
AUDIO_BYTES = AUDIO_RATE // FPS * BLOCK_ALIGN


def _chunk(kind: bytes, payload: bytes) -> bytes:
    return pack("<4sI", kind, len(payload)) + payload + bytes(len(payload) % 2)


def _header(width: int, height: int, frames: int, video_bytes: int, pair_bytes: int, mjpg: bool) -> bytes:
    # AVIF_HASINDEX | AVIF_ISINTERLEAVED. The video stream is the first stream.
    main = pack("<14I", 1_000_000 // FPS, pair_bytes * FPS, 0, 0x110, frames,
                0, 2, video_bytes, width, height, 0, 0, 0, 0)
    stream = "<4s4sIHH8I4h"
    video = pack(stream, b"vids", b"MJPG" if mjpg else b"DIB ", 0, 0, 0, 0, 1, FPS, 0, frames,
                 video_bytes, 0xFFFFFFFF, 0, 0, 0, width, height)
    # BITMAPINFOHEADER: only BI_RGB stores bottom-up rows. JPEG packets vary in size.
    bitmap = pack("<IiiHH4sIiiII", 40, width, height, 1, 24, b"MJPG" if mjpg else bytes(4),
                  width * height * 3, 0, 0, 0, 0)
    video_list = _chunk(b"LIST", b"strl" + _chunk(b"strh", video) + _chunk(b"strf", bitmap))

    rate = AUDIO_RATE * BLOCK_ALIGN
    samples = frames * AUDIO_RATE // FPS
    audio = pack(stream, b"auds", bytes(4), 0, 0, 0, 0, BLOCK_ALIGN, rate, 0, samples,
                 AUDIO_BYTES, 0xFFFFFFFF, BLOCK_ALIGN, 0, 0, 0, 0)
    pcm_format = pack("<HHIIHH", 1, 2, AUDIO_RATE, rate, BLOCK_ALIGN, 16)
    audio_list = _chunk(b"LIST", b"strl" + _chunk(b"strh", audio) + _chunk(b"strf", pcm_format))
    return _chunk(b"LIST", b"hdrl" + _chunk(b"avih", main) + video_list + audio_list)


def write_avi(stream: BinaryIO, *, width: int = WIDTH, height: int = HEIGHT,
              frames: int = FRAME_COUNT, video: Callable[[int], bytes] = dib) -> None:
    if width % 4:
        raise ValueError("DIB rows must not need padding")
    _interleave(stream, width, height, video, (width * height * 3,) * frames, mjpg=False)


def write_mjpeg(stream: BinaryIO) -> None:
    from . import mjpeg
    # Only the short compressed fixture is materialized to calculate RIFF lengths.
    pictures = [mjpeg.picture(frame) for frame in range(FRAME_COUNT)]
    _interleave(stream, mjpeg.WIDTH, mjpeg.HEIGHT, pictures.__getitem__,
                tuple(map(len, pictures)), mjpg=True)


def _interleave(stream: BinaryIO, width: int, height: int, video: Callable[[int], bytes],
                sizes: tuple[int, ...], *, mjpg: bool) -> None:
    frames = len(sizes)
    video_bytes = max(sizes)
    overhead = 8 + 8 + AUDIO_BYTES
    pair_bytes = overhead + video_bytes + video_bytes % 2
    header = _header(width, height, frames, video_bytes, pair_bytes, mjpg)
    movie_bytes = 4 + frames * overhead + sum(size + size % 2 for size in sizes)
    index_bytes = frames * 2 * 16
    riff_bytes = 4 + len(header) + 8 + movie_bytes + 8 + index_bytes
    if riff_bytes + 8 >= 2**31:
        raise ValueError("fixture exceeds legacy AVI limit")
    stream.write(pack("<4sI4s", b"RIFF", riff_bytes, b"AVI "))
    stream.write(header)
    stream.write(pack("<4sI4s", b"LIST", movie_bytes, b"movi"))
    # idx1 points to chunk headers relative to the 'movi' FourCC, not file start.
    base = stream.tell() - 4
    index = bytearray()
    pulse, quiet = pcm(0), pcm(1)
    tag = b"00dc" if mjpg else b"00db"
    for frame, length in enumerate(sizes):
        for kind, payload, size in ((tag, video(frame), length),
                                    (b"01wb", quiet if frame % FPS else pulse, AUDIO_BYTES)):
            if len(payload) != size:
                raise ValueError(f"invalid {kind!r} payload at frame {frame}")
            index.extend(pack("<4sIII", kind, 0x10, stream.tell() - base, size))
            stream.write(pack("<4sI", kind, size))
            stream.write(payload)
            if size % 2:
                stream.write(b"\0")
    stream.write(_chunk(b"idx1", index))
