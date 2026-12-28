#!/usr/bin/env python3
"""Generate local media.sync WAV/AVI, Motion JPEG or continuous timecode in a new directory."""

import argparse
from pathlib import Path
import wave

from media_tools import timecode
from media_tools.avi import write_avi, write_mjpeg
from media_tools.content import AUDIO_RATE, FPS, FRAME_COUNT, pcm


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, metavar="NEW_DIR", required=True,
                        help="New directory under an existing parent; never overwritten")
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--long", action="store_true",
                       help="Write only long.avi (30 minutes, about 1.5 GiB)")
    modes.add_argument("--mjpeg", action="store_true",
                       help="Write only sync-mjpeg.avi (6 seconds, MJPG/PCM16)")
    parser.add_argument("--seconds", type=int, help="Shorten --long for smoke tests (1–1800 seconds)")
    args = parser.parse_args()
    if args.seconds is not None and (not args.long or not 1 <= args.seconds <= timecode.SECONDS):
        parser.error("--seconds requires --long and must be between 1 and 1800")
    output = args.output
    try:
        output.mkdir()
    except OSError as error:
        parser.error(f"cannot create output directory: {error}")

    try:
        if args.mjpeg:
            with (output / "sync-mjpeg.avi").open("xb") as stream:
                write_mjpeg(stream)
            print(f"media.sync: {output / 'sync-mjpeg.avi'} (MJPG/PCM16, {FRAME_COUNT} frames)")
            return
        if args.long:
            seconds = args.seconds or timecode.SECONDS
            with (output / "long.avi").open("xb") as stream:
                write_avi(stream, width=timecode.WIDTH, height=timecode.HEIGHT,
                          frames=seconds * FPS, video=timecode.dib)
            print(f"media.sync: {output / 'long.avi'} ({seconds}s, {seconds * FPS} frames)")
            return
        with (output / "sync.wav").open("xb") as stream, wave.open(stream, "wb") as audio:
            audio.setnchannels(2)
            audio.setsampwidth(2)
            audio.setframerate(AUDIO_RATE)
            for frame in range(FRAME_COUNT):
                audio.writeframesraw(pcm(frame))
        with (output / "sync.avi").open("xb") as stream:
            write_avi(stream)
    except (OSError, wave.Error) as error:
        parser.exit(1, f"incomplete fixture in {output}: {error}\n")
    print(f"media.sync: {output / 'sync.wav'} and {output / 'sync.avi'}")


if __name__ == "__main__":
    main()
