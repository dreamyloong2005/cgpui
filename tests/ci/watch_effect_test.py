"""Deterministic H2 snapshots, debounce, diagnostics and supersession."""
import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/dev'))
import watch_effect as watch


class WatchTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.source = self.root / 'progress.slang'
        self.live = self.root / 'live.json'
        self.include = self.root / 'color.slang'
        self.include.write_bytes(b'green')
        self.source.write_bytes(b'#include "color.slang"\n')
        self.feed = watch.EffectWatch(self.source, self.live, self.root)
        self.clock = 0
        timer = patch.object(watch.time, 'monotonic', side_effect=lambda: self.clock)
        timer.start()
        self.addCleanup(timer.stop)

    def publish(self):
        self.feed.poll()
        self.clock += .11
        self.feed.poll()

    def test_slang_line_and_caret(self):
        self.assertEqual(watch.diagnostic('failed\nC:/project/color.slang(4): error 3: bad\n'
                                          '  return;\n  ^~~~~\n'), (4, 3, 'color.slang: error 3: bad'))
        self.assertEqual(watch.diagnostic('/src/demo.slang:7:9: broken'), (7, 9, 'demo.slang: broken'))
        self.assertEqual(watch.diagnostic('color.slang(3): unexpected end'), (3, 0, 'color.slang: unexpected end'))

    def test_include_graph(self):
        self.include.write_bytes(b'#include "child.slang"')
        child = self.root / 'child.slang'
        child.write_bytes(b'abc')
        self.assertEqual(watch.snapshot(self.source)[Path('child.slang')], b'abc')
        for bad in (b'#include "color.slang"', b'#include "../file.slang"', b'#include <x>',
                    b'#include "missing.slang"', b'import a;', b'x' * 524288):
            child.write_bytes(bad)
            with self.assertRaises(ValueError):
                watch.snapshot(self.source)

    def test_debounce_and_config_reuse(self):
        with patch.object(watch, 'build_snapshot', side_effect=lambda n,f,p: p.write_bytes(b'compiled')) as build:
            self.feed.poll()
            self.assertFalse(self.feed.path.exists())
            self.include.write_bytes(b'red')
            self.publish()
            self.publish()
            self.live.write_bytes(b'config')
            self.publish()
            self.assertEqual(build.call_count, 1)
            data = self.feed.path.read_bytes()
            self.assertEqual(struct.unpack('<4sQIIIII', data[:32]), (b'CGL1', 3, 0, 0, 6, 8, 0))
            self.assertEqual(data[32:], b'configcompiled')

    def test_late_compile_is_discarded(self):
        def late(name, files, output):
            self.include.write_bytes(b'new')
            output.write_bytes(b'old')
        with patch.object(watch, 'build_snapshot', side_effect=late):
            self.publish()
        self.assertFalse(self.feed.path.exists())
        with patch.object(watch, 'build_snapshot', side_effect=SystemExit('x.slang:4:2: error')):
            self.publish()
        data = self.feed.path.read_bytes()
        self.assertEqual(struct.unpack('<4sQIIIII', data[:32])[1:6], (2, 4, 2, 0, 0))

    def test_target_survives_include_rebuild_and_live_config_reuse(self):
        def compile_one(name, files, output, *, target):
            output.write_bytes(target.encode() + files[Path('color.slang')])

        for backend in ('dx12', 'vulkan', 'metal'):
            with self.subTest(backend=backend), patch.object(watch, 'build_snapshot', side_effect=compile_one) as build:
                self.include.write_bytes(b'green')
                self.live.write_bytes(b'first')
                self.feed = watch.EffectWatch(self.source, self.live, self.root, target=backend)
                self.publish()
                self.live.write_bytes(b'second')
                self.publish()
                self.assertEqual(build.call_count, 1)
                self.assertEqual(self.feed.path.read_bytes()[32:], b'second' + backend.encode() + b'green')
                self.include.write_bytes(b'red')
                self.publish()
                self.assertEqual(build.call_count, 2)
                self.assertEqual(self.feed.path.read_bytes()[32:], b'second' + backend.encode() + b'red')
        with self.assertRaises(ValueError):
            watch.EffectWatch(self.source, self.live, self.root, target='spirv')

    def test_cli_selects_only_the_child_renderer(self):
        for backend in (None, 'dx12', 'vulkan', 'metal'):
            args = [str(self.source), '--inspector', str(self.root / 'inspector')]
            if backend:
                args.extend(['--target', backend])
            with self.subTest(backend=backend), patch.dict(os.environ, CGPUI_RENDERER='auto'), \
                    patch.object(watch.subprocess, 'Popen') as launch:
                launch.return_value.poll.return_value = launch.return_value.returncode = 7
                self.assertEqual(watch.main(args), 7)
                self.assertIn('--watch-effect', launch.call_args.args[0])
                expected = None if backend == 'metal' else backend or 'auto'
                self.assertEqual(launch.call_args.kwargs['env'].get('CGPUI_RENDERER'), expected)
                self.assertEqual(os.environ['CGPUI_RENDERER'], 'auto')


if __name__ == '__main__':
    unittest.main()
