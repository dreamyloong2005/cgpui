"""Offline scalar protocol fixtures; no download or native program needed."""
from contextlib import redirect_stdout
from io import BytesIO, StringIO
from pathlib import Path
import sys
from unicodedata import bidirectional
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import check_text_bidi_scalars as check

CHARS = 'BidiCharacterTest.txt'
TYPES = 'BidiTest.txt'


class TextBidiScalars(unittest.TestCase):
    def test_both_originals_required(self):
        for name in (CHARS, TYPES):
            with patch.object(Path, 'open', return_value=BytesIO(b'# changed\n')):
                with self.assertRaisesRegex(ValueError, name):
                    check.read(name, Path('.'))

    def test_character_vectors_keep_marks_x9_and_original_offsets_in_scalars(self):
        data = b'# heading\n05D0 0333 2060;2;1;1 1 x;1 0\n'
        self.assertEqual(list(check.vectors(CHARS, data)),
                         [(2, '2', '\u05d0\u0333\u2060', '1;1 1 x;1 0')])

    def test_class_representatives(self):
        self.assertEqual(len(check.SCALAR), 23)
        for kind, value in check.SCALAR.items():
            self.assertEqual(bidirectional(value), kind)
            self.assertNotIn(value, '\r\n\x1a')
        self.assertEqual(check.SCALAR['ON'], '!')
        self.assertEqual(check.SCALAR['B'], '\u2029')
        self.assertEqual(check.SCALAR['S'], '\t')

    def test_class_masks_and_directives(self):
        data = (b'@Levels:\tx\n@Reorder:\t\nBN; 7\n'
                b'@Levels: 1\n@Reorder: 0\nR; 5 # auto and RTL\nAL; 2\n')
        self.assertEqual(list(check.vectors(TYPES, data)), [
            (3, '2', '\u2060', '0;x;'), (3, '0', '\u2060', '0;x;'), (3, '1', '\u2060', '1;x;'),
            (6, '2', '\u05d0', '1;1;0'), (6, '1', '\u05d0', '1;1;0'), (7, '0', '\u0627', '0;1;0'),
        ])
        for malformed in (b'L; 3', data + b'PDF; 0', data + b'PDF; 8'):
            with self.assertRaises(ValueError):
                list(check.vectors(TYPES, malformed))

    def test_auto_ignores_isolate_contents_not_embeddings(self):
        for tokens, expected in [('FSI L RLI L PDI PDI AL', '1'), ('LRI R PDI L', '0'),
                                 ('RLI AL', '0'), ('PDI EN AL', '1'), ('LRO R PDF', '1')]:
            self.assertEqual(check.auto_base(tokens.split()), expected)

    def test_exact_request_and_response(self):
        data = b'@Levels: 0 0 0\n@Reorder: 0 1 2\nWS S B; 2\n'
        with patch.dict(check.EXPECTED, {TYPES: (1, 0, 0)}), patch.object(check.subprocess, 'run') as run:
            run.return_value.stdout = b'0;0 0 0;0 1 2\r\n'
            log = StringIO()
            with redirect_stdout(log):
                self.assertEqual(check.compare('test', TYPES, data), 0)
                self.assertEqual(run.call_args.args[0], ['test', '--scalars'])
                self.assertEqual(run.call_args.kwargs['input'], '0 \t\u2029\n'.encode())
                run.return_value.stdout = b'0;0 0 0;0 2 1\n'
                self.assertEqual(check.compare('test', TYPES, data), 1)
            self.assertIn('BidiTest.txt:3: base=0', log.getvalue())
            for response in (b'', b'0;0 0 0;0 1 2\n\n'):
                run.return_value.stdout = response
                with self.assertRaisesRegex(ValueError, 'expected 1 results'):
                    check.compare('test', TYPES, data)
            with self.assertRaisesRegex(ValueError, 'Unexpected scope'):
                check.compare('test', TYPES, b'# no rows')


if __name__ == '__main__':
    unittest.main()
