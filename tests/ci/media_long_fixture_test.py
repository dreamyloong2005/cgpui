"""Inspect continuous media.sync AVI data independently of the writer and native codecs."""
from hashlib import sha256
from mmap import ACCESS_READ, mmap
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

from media_fixture_test import COLORS, WRITER, chunks


# Read the human-facing 5x7 timecode, not just the binary counter.
GLYPHS = {
    (14, 17, 19, 21, 25, 17, 14): '0', (4, 12, 4, 4, 4, 4, 14): '1',
    (14, 17, 1, 2, 4, 8, 31): '2', (30, 1, 1, 14, 1, 1, 30): '3',
    (2, 6, 10, 18, 31, 2, 2): '4', (31, 16, 16, 30, 1, 1, 30): '5',
    (14, 16, 16, 30, 17, 17, 14): '6', (31, 1, 2, 4, 8, 8, 8): '7',
    (14, 17, 17, 14, 17, 17, 14): '8', (14, 17, 17, 15, 1, 1, 14): '9',
    (0, 4, 4, 0, 4, 4, 0): ':',
}


def rgb(dib, x, y):
    offset = ((71 - y) * 128 + x) * 3
    return tuple(dib[offset:offset+3][::-1])


def timecode(dib):
    result = ''
    for x in range(8, 104, 12):
        glyph = tuple(sum(16 >> bit for bit in range(5)
                          if rgb(dib, x + 2 * bit, y) == (255, 255, 255))
                      for y in range(28, 42, 2))
        result += GLYPHS[glyph]
    return result


class LongFixtureTest(unittest.TestCase):
    def setUp(self):
        work = TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name) / 'long'
        self.cmd = [sys.executable, '-B', str(WRITER), '--output', str(self.root)]

    def test_invalid_duration_creates_nothing(self):
        for args in (['--seconds', '1'], ['--long', '--seconds', '0'],
                     ['--long', '--seconds', '-1'], ['--long', '--seconds', '1801']):
            result = subprocess.run(self.cmd + args, capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 2)
            self.assertFalse(self.root.exists())

    def test_minute_boundary_and_no_overwrite(self):
        cmd = self.cmd + ['--long', '--seconds', '61']
        subprocess.run(cmd, check=True, capture_output=True, timeout=30)
        path = self.root / 'long.avi'
        self.assertEqual(list(self.root.iterdir()), [path])
        self.assertEqual(subprocess.run(cmd, capture_output=True, timeout=10).returncode, 2)
        self.validate_file(path, 61)

    def validate_file(self, path, seconds):
        # Also usable for a separately generated 1800 s acceptance file without
        # allocating the whole movie or requiring that much disk on CI hosts.
        with path.open('rb') as file, mmap(file.fileno(), 0, access=ACCESS_READ) as data:
            frames = seconds * 25
            self.assertLess(len(data), 2**31)
            self.assertEqual(struct.unpack_from('<4sI4s', data), (b'RIFF', len(data) - 8, b'AVI '))
            hdrl, movi, idx = chunks(data, 12, len(data))
            self.assertEqual((hdrl[0], movi[0], idx[0]), (b'LIST', b'LIST', b'idx1'))
            self.assertEqual(data[hdrl[1]:hdrl[1]+4], b'hdrl')
            self.assertEqual(data[movi[1]:movi[1]+4], b'movi')
            avih, video, audio = chunks(data, hdrl[1]+4, hdrl[2])
            main = struct.unpack_from('<14I', data, avih[1])
            self.assertEqual((main[0], main[4], main[6], main[8], main[9]), (40000, frames, 2, 128, 72))
            for stream, kind, hz in ((video, b'vids', 25), (audio, b'auds', 48000)):
                desc, fmt = chunks(data, stream[1]+4, stream[2])
                self.assertEqual((desc[0], fmt[0]), (b'strh', b'strf'))
                self.assertEqual(data[desc[1]:desc[1]+4], kind)
                scale, rate, first, count = struct.unpack_from('<4I', data, desc[1]+20)
                self.assertEqual((hz * scale, first, count), (rate, 0, hz * seconds))
                if kind == b'vids':
                    self.assertEqual(struct.unpack_from('<IiiHHII', data, fmt[1]), (40, 128, 72, 1, 24, 0, 27648))
                else:
                    self.assertEqual(struct.unpack_from('<HHIIHH', data, fmt[1]), (1, 2, 48000, 192000, 4, 16))
            self.assertEqual(idx[2] - idx[1], frames * 32)
            entries = chunks(data, movi[1]+4, movi[2])
            for frame in range(frames):
                for lane, (kind, size) in enumerate(((b'00db', 27648), (b'01wb', 7680))):
                    tag, start, end = next(entries)
                    self.assertEqual((tag, end - start), (kind, size))
                    self.assertEqual(struct.unpack_from('<4sIII', data, idx[1]+32*frame+16*lane),
                                     (kind, 16, start - 8 - movi[1], size))
                    if lane:
                        pcm = data[start:end]
                    else:
                        dib = data[start:end]
                sec, tick = divmod(frame, 25)
                self.assertEqual(rgb(dib, 10, 8), COLORS[sec % 6])
                self.assertEqual(rgb(dib, 105, 53), (41, 57, 78) if tick else (255, 255, 255))
                for bit in range(16):
                    value = 255 if frame & (1 << bit) else 0
                    self.assertEqual(rgb(dib, 10 + 4 * bit, 56), (value,) * 3)
                if tick in (0, 24):
                    self.assertEqual(timecode(dib), f'{sec // 60:02d}:{sec % 60:02d}:{tick:02d}')
                if tick:
                    self.assertEqual(pcm, bytes(7680))
                else:
                    # Original 40 ms stereo pulse from the reference six-second WAV.
                    self.assertEqual(sha256(pcm).hexdigest(),
                                     '1459689244885486581486d6e511b38bccbc9646d36b1c5e97954b32795e9fd2')
            self.assertIsNone(next(entries, None))


if __name__ == '__main__':
    unittest.main()
