"""Read the generated AVI, JPEG markers, block counters and PCM without loading the writer."""

from hashlib import sha256
from pathlib import Path
from struct import unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

from media_fixture_test import WRITER, chunks


class MotionJpegFixture(unittest.TestCase):
    def setUp(self):
        work = TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name) / 'mjpeg'
        self.cmd = [sys.executable, '-B', str(WRITER), '--mjpeg', '--output', str(self.root)]

    def test_exclusive_options(self):
        for extra in (['--seconds', '1'], ['--long', '--seconds', '1']):
            result = subprocess.run(self.cmd + extra, capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 2)
            self.assertFalse(self.root.exists())

    def test_local_movie(self):
        subprocess.run(self.cmd, capture_output=True, timeout=15, check=True)
        path = self.root / 'sync-mjpeg.avi'
        self.assertEqual(list(self.root.iterdir()), [path])
        data = path.read_bytes()
        self.assertEqual(subprocess.run(self.cmd, capture_output=True, timeout=10).returncode, 2)
        self.assertEqual(path.read_bytes(), data)
        self.assertEqual(unpack_from('<4sI4s', data), (b'RIFF', len(data) - 8, b'AVI '))
        hdrl, movi, idx = chunks(data, 12, len(data))
        self.assertEqual([hdrl[0], movi[0], idx[0]], [b'LIST', b'LIST', b'idx1'])
        self.assertEqual(data[hdrl[1]:hdrl[1]+4], b'hdrl')
        self.assertEqual(data[movi[1]:movi[1]+4], b'movi')
        self.assertEqual(idx[2] - idx[1], 300 * 16)
        main, video, audio = chunks(data, hdrl[1]+4, hdrl[2])
        avih = unpack_from('<14I', data, main[1])
        self.assertEqual((avih[0], avih[4], avih[6], avih[8], avih[9]), (40000, 150, 2, 128, 80))
        for lane, tag, rate, count in ((video, b'vids', 25, 150), (audio, b'auds', 48000, 288000)):
            desc, fmt = chunks(data, lane[1]+4, lane[2])
            self.assertEqual((desc[0], fmt[0]), (b'strh', b'strf'))
            self.assertEqual(data[desc[1]:desc[1]+4], tag)
            scale, hz, first, length = unpack_from('<4I', data, desc[1]+20)
            self.assertEqual((scale * rate, first, length), (hz, 0, count))
            if lane == video:
                self.assertEqual(data[desc[1]+4:desc[1]+8], b'MJPG')
                self.assertEqual(unpack_from('<IiiHH4s', data, fmt[1]), (40, 128, 80, 1, 24, b'MJPG'))
            else:
                self.assertEqual(unpack_from('<HHIIHH', data, fmt[1]), (1, 2, 48000, 192000, 4, 16))
        entries = list(chunks(data, movi[1] + 4, movi[2]))
        self.assertEqual(len(entries), 300)
        lengths = set()
        for n, (kind, begin, end) in enumerate(entries):
            frame = n // 2
            self.assertEqual(kind, b'01wb' if n % 2 else b'00dc')
            self.assertEqual(unpack_from('<4sIII', data, idx[1]+16*n),
                             (kind, 16, begin - 8 - movi[1], end - begin))
            block = data[begin:end]
            if kind == b'00dc':
                if len(block) % 2:
                    self.assertEqual(data[end], 0)
                lengths.add(len(block))
                self.check_jpeg(block, frame)
            elif frame % 25:
                self.assertEqual(block, bytes(7680))
            else:
                self.assertEqual(sha256(block).hexdigest(),
                                 '1459689244885486581486d6e511b38bccbc9646d36b1c5e97954b32795e9fd2')
        self.assertEqual({n % 2 for n in lengths}, {0, 1})
        self.assertEqual(max(lengths), avih[7])

    def check_jpeg(self, data, frame):
        self.assertEqual(data[:2] + data[-2:], b'\xff\xd8\xff\xd9')
        segments = {}
        pos = 2
        for marker in (0xe0, 0xdb, 0xc0, 0xc4, 0xda):
            prefix, tag, length = unpack_from('>BBH', data, pos)
            self.assertEqual((prefix, tag), (255, marker))
            segments[marker] = data[pos+4:pos+length+2]
            pos += length + 2
        self.assertEqual(segments[0xdb], bytes(1) + bytes([8]) * 64)
        self.assertEqual(segments[0xc0], bytes.fromhex('08 0050 0080 03 012200 021100 031100'))
        self.assertEqual(segments[0xda], bytes.fromhex('03 0100 0200 0300 003f00'))
        dht = segments[0xc4]
        self.assertEqual(dht[:17], bytes([0, 0, 0, 0, 9]) + bytes(12))
        self.assertEqual(dht[17:26], bytes(range(9)))
        self.assertEqual(dht[26:], bytes([16, 1]) + bytes(16))
        payload = data[pos:-2]
        self.assertNotIn(b'\xff', payload.replace(b'\xff\x00', b''))
        bits = ''.join(f'{n:08b}' for n in payload.replace(b'\xff\0', b'\xff'))
        at = 0
        last = [128, 128, 128]
        mcus = []
        for _ in range(40):
            mcu = []
            for channel in (0, 0, 0, 0, 1, 2):
                category = int(bits[at:at+4], 2)
                self.assertLessEqual(category, 8)
                at += 4
                if category:
                    difference = int(bits[at:at+category], 2)
                    if bits[at] == '0':
                        difference -= (1 << category) - 1
                    last[channel] += difference
                    at += category
                self.assertEqual(bits[at], '0')  # AC EOB
                at += 1
                mcu.append(last[channel])
            mcus.append(mcu)
        self.assertEqual(bits[at:], '1' * (-at % 8))
        self.assertEqual(mcus[0], [48] * 4 + [128, 128])
        self.assertEqual(mcus[32], [16] * 4 + [128, 128])
        self.assertEqual(mcus[1 + frame // 25], [216] * 4 + [52, 154])
        self.assertEqual(mcus[22], [64 if frame % 25 else 240] * 4 + [128, 128])
        digits = [y for mcu in mcus[16:21] for y in mcu[:2]][1:9]
        self.assertEqual(digits, [224 if frame & (1 << bit) else 40 for bit in range(8)])


if __name__ == '__main__':
    unittest.main()
