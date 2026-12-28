"""Bounded input and content-based reuse in the live Shader producer."""
from io import BytesIO
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/dev'))
import effect_sources as sources
import watch_effect as watch


class ShortReader(BytesIO):
    def __init__(self, data):
        super().__init__(data)
        self.requests = []

    def read(self, size):
        self.requests.append(size)
        return super().read(min(3, size))


class EffectSources(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()
        self.entry = self.root / 'progress.slang'
        self.entry.write_bytes(b'#include "color.slang"\n')
        self.color = self.root / 'color.slang'
        self.color.write_bytes(b'green')
        self.feed = watch.EffectWatch(self.entry, self.root / 'live.json', self.root)

    def test_short_reads_and_overflow_sentinel(self):
        for data, limit in [(b'', 0), (b'green', 5), (b'green', 4), (b'x', 0), (b'green', 524288)]:
            reader = ShortReader(data)
            with self.subTest(limit=limit, data=data), patch.object(Path, 'open', return_value=reader) as opened:
                if len(data) > limit:
                    with self.assertRaisesRegex(ValueError, 'budget'):
                        sources.read_bounded(self.entry, limit)
                else:
                    self.assertEqual(sources.read_bounded(self.entry, limit), data)
                opened.assert_called_once_with('rb')
                self.assertLessEqual(reader.requests[0], min(limit + 1, 4096))
                for i, n in enumerate(reader.requests):
                    self.assertTrue(0 < n <= limit + 1 - min(len(data), i * 3))

    def test_small_input_does_not_request_the_whole_budget(self):
        reader = ShortReader(b'x')
        with patch.object(Path, 'open', return_value=reader):
            self.assertEqual(sources.read_bounded(self.entry, 524288), b'x')
        self.assertLessEqual(max(reader.requests), 4096)

    def test_invalid_limits_and_reads(self):
        with patch.object(Path, 'open') as opened:
            with self.assertRaisesRegex(ValueError, 'budget'):
                sources.read_bounded(self.entry, -2)
            opened.assert_not_called()
            for invalid in (None, 'not bytes', b'xx'):
                opened.return_value.__enter__.return_value.read.return_value = invalid
                with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, 'invalid binary read'):
                    sources.read_bounded(self.entry, 0)

    def test_budget_includes_unchanged_files(self):
        self.color.write_bytes(b' ' * (524288 - self.entry.stat().st_size))
        self.feed.poll()
        self.assertFalse(self.feed.pending.error)
        self.entry.write_bytes(self.entry.read_bytes() + b' ')
        self.feed.poll()
        self.assertIn('budget', self.feed.pending.error)

    def test_prior_success_never_skips_path_resolution(self):
        self.feed.poll()
        resolve = Path.resolve
        with patch.object(Path, 'resolve', lambda path: self.root.parent if path == self.color else resolve(path)):
            self.feed.poll()
        self.assertIn('outside effect directory', self.feed.pending.error)
        self.feed.poll()
        self.assertFalse(self.feed.pending.error)

    def test_reused_subtree_still_counts_against_file_and_depth_limits(self):
        names = [f's{i}.slang' for i in range(32)]
        lines = [f'#include "{name}"\n'.encode() for name in names]
        for name in names:
            (self.root / name).write_bytes(b'')
        self.entry.write_bytes(b''.join(lines[:31]) + lines[0])
        self.feed.poll()
        self.assertEqual(len(self.feed.pending.files), 32)
        (self.root / names[30]).write_bytes(lines[31])
        self.feed.poll()
        self.assertIn('32 Slang', self.feed.pending.error)
        for i in range(15):
            (self.root / names[i]).write_bytes(lines[i + 1])
        self.entry.write_bytes(lines[1])
        self.feed.poll()
        self.assertEqual(len(self.feed.pending.files), 16)
        self.entry.write_bytes(lines[0])
        self.feed.poll()
        self.assertIn('nested too deeply', self.feed.pending.error)

    def test_unchanged_includes_still_observe_same_stamp_edits(self):
        stamp = self.color.stat()
        with patch.object(sources, 'INCLUDE', wraps=sources.INCLUDE) as include:
            self.feed.poll()
            self.assertEqual(include.finditer.call_count, 2)
            self.feed.live.write_bytes(b'new config')
            self.feed.poll()
            self.assertEqual(include.finditer.call_count, 2)
            self.color.write_bytes(b'white')
            os.utime(self.color, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
            self.feed.poll()
            self.assertEqual(self.feed.pending.files[Path('color.slang')], b'white')
            self.assertEqual(include.finditer.call_count, 3)
            self.assertEqual(self.feed.revision, 3)

    def test_missing_replaced_and_detached_dependency(self):
        self.feed.poll()
        self.color.unlink()
        self.feed.poll()
        self.assertIn('regular file', self.feed.pending.error)
        for bad in (b'import x;', b'#include "progress.slang"'):
            self.color.write_bytes(bad)
            self.feed.poll()
            self.assertTrue(self.feed.pending.error)
        self.color.write_bytes(b'green')
        self.feed.poll()
        self.assertFalse(self.feed.pending.error)
        self.entry.write_bytes(b'no includes')
        self.feed.poll()
        self.color.unlink()
        self.feed.poll()
        self.assertEqual(self.feed.pending.files, {Path('progress.slang'): b'no includes'})

    def test_late_edit_of_reused_include_discards_result(self):
        def build(name, files, output):
            self.color.write_bytes(b'white')
            output.write_bytes(b'old')

        with patch.object(watch, 'build_snapshot', side_effect=build):
            self.feed.poll()
            self.feed.deadline = 0
            self.feed.poll()
        self.assertFalse(self.feed.path.exists())
        self.feed.poll()
        self.assertEqual(self.feed.pending.files[Path('color.slang')], b'white')


if __name__ == '__main__':
    unittest.main()
