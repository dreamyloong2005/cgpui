"""Validate the offline media.sync files without importing the writer or playing audio."""
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
import wave

WRITER = Path(__file__).resolve().parents[2] / 'scripts/dev/media_fixture.py'
COLORS = ((51, 211, 186), (255, 183, 77), (112, 163, 255),
          (255, 115, 141), (179, 143, 255), (165, 214, 103))


def chunks(data, pos, end):
    while pos < end:
        kind, length = struct.unpack_from('<4sI', data, pos)
        first = pos + 8
        pos = first + length + (length % 2)
        if pos > end:
            raise ValueError('chunk runs past its parent')
        yield kind, first, first + length


def rgb(data, x, y):
    at = ((179 - y) * 320 + x) * 3
    return tuple(data[at:at + 3][::-1])


class FixtureTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        work = TemporaryDirectory()
        cls.addClassCleanup(work.cleanup)
        cls.root = Path(work.name) / 'fixture'
        cls.cmd = [sys.executable, '-B', str(WRITER), '--output', str(cls.root)]
        subprocess.run(cls.cmd, check=True, capture_output=True, timeout=30)

    def test_refuses_existing_directory(self):
        marker = self.root / 'keep'
        marker.write_bytes(b'original')
        self.assertNotEqual(subprocess.run(self.cmd, capture_output=True, timeout=30).returncode, 0)
        self.assertEqual(marker.read_bytes(), b'original')

    def test_streams_index_and_pts(self):
        with wave.open(str(self.root / 'sync.wav'), 'rb') as wav:
            self.assertEqual(wav.getparams()[:5], (2, 2, 48000, 288000, 'NONE'))
            pcm = wav.readframes(288000)
        data = (self.root / 'sync.avi').read_bytes()
        self.assertEqual(struct.unpack_from('<4sI4s', data), (b'RIFF', len(data) - 8, b'AVI '))
        header, movi, index = chunks(data, 12, len(data))
        self.assertEqual([header[0], movi[0], index[0]], [b'LIST', b'LIST', b'idx1'])
        self.assertEqual(data[header[1]:header[1]+4], b'hdrl')
        self.assertEqual(data[movi[1]:movi[1]+4], b'movi')
        avih, video, audio = chunks(data, header[1] + 4, header[2])
        self.assertEqual(avih[0], b'avih')
        main = struct.unpack_from('<14I', data, avih[1])
        self.assertEqual((main[0], main[4], main[6], main[8], main[9]), (40000, 150, 2, 320, 180))
        for stream, kind, rate, count in ((video, b'vids', 25, 150), (audio, b'auds', 48000, 288000)):
            self.assertEqual(data[stream[1]:stream[1]+4], b'strl')
            desc, fmt = chunks(data, stream[1]+4, stream[2])
            self.assertEqual((desc[0], fmt[0]), (b'strh', b'strf'))
            self.assertEqual(data[desc[1]:desc[1]+4], kind)
            scale, freq, start, length = struct.unpack_from('<4I', data, desc[1]+20)
            self.assertEqual((scale * rate, start, length), (freq, 0, count))
        entries = list(chunks(data, movi[1]+4, movi[2]))
        self.assertEqual((len(entries), index[2] - index[1]), (300, 300 * 16))
        for n, (kind, start, end) in enumerate(entries):
            pts = n // 2
            block = data[start:end]
            expected = (b'01wb', 7680) if n % 2 else (b'00db', 172800)
            self.assertEqual((kind, len(block)), expected)
            self.assertEqual(struct.unpack_from('<4sIII', data, index[1]+16*n),
                             (kind, 16, start - 8 - movi[1], len(block)))
            if n % 2:
                self.assertEqual(block, pcm[pts*7680:(pts+1)*7680])
                if pts % 25:
                    self.assertFalse(any(block))
                else:
                    self.assertEqual(struct.unpack_from('<hh', block, 102*4), (1448, 1024))
                    self.assertEqual(struct.unpack_from('<hh', block, 108*4), (2048, 0))
            else:
                self.assertEqual(rgb(block, 28, 34), COLORS[pts // 25])
                self.assertEqual(rgb(block, 28, 145), (13, 21, 34))
                flash = (41, 57, 78) if pts % 25 else (255, 255, 255)
                self.assertEqual(rgb(block, 280, 116), flash)


if __name__ == '__main__':
    unittest.main()
