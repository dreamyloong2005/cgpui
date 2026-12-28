"""Only an actual run of each MJPEG program can satisfy the Linux decoder gate."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import media_offline

MJPEG = """MJPG color, DIB, PCM, repeat and seek OK
MJPG packet boundaries, tables and index limits OK
MJPG silent worker, seek, failure, replay and close OK
MJPG 128x80 frames=150 pcm=288000 seek=100 EOS OK
"""
PROBE = "MJPG probe predicates OK input=synthetic physical_sync=untested\n"


class MotionJpegGate(unittest.TestCase):
    def test_probe_evidence_is_separate_from_decode(self):
        media_offline.verify_probe(PROBE)
        for invalid in (MJPEG, PROBE * 2, 'SKIP: synthetic probe', PROBE.replace('synthetic', 'native')):
            with self.subTest(log=invalid), self.assertRaises(ValueError):
                media_offline.verify_probe(invalid)

    def test_missing_skipped_or_duplicate_result_is_an_error(self):
        media_offline.verify_mjpeg(MJPEG)
        for line in MJPEG.splitlines():
            for log in (MJPEG.replace(line, ''), MJPEG + line, MJPEG.replace(line, 'SKIP: ' + line),
                        MJPEG + 'SKIP: missing fixture'):
                with self.subTest(log=log), self.assertRaises(ValueError):
                    media_offline.verify_mjpeg(log)


if __name__ == '__main__':
    unittest.main()
