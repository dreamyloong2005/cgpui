"""The B2 source copy must follow the declared renderer graph, not nearby files."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import tomllib
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from scripts.dev.size_tools import workspace as b2

CODEC = 'packages/image-codec'
RENDERER = 'packages/renderer/mcpp.toml'
LEAF = CODEC + '/mcpp.toml'
UNITS = ['src/renderer/image_decode_stb.cpp', 'src/renderer/image_format_detection.cpp']
GLOB = '"../../src/renderer/*.cpp"'
LEGACY = f'[build]\nsources = [{GLOB}]\n'
EXCLUSIONS = ', '.join('"!../../' + path + '"' for path in UNITS)
SPLIT = ('[dependencies]\ncgpui.image-codec = { path = "../image-codec" }\n'
         f'[build]\nsources = [{GLOB}, {EXCLUSIONS}]\n')
PACKAGE = ('[package]\nnamespace = "cgpui"\nname = "image-codec"\n[build]\nsources = ['
           + ', '.join('"../../' + path + '"' for path in UNITS) + ']')


class B2CodecTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.object(b2.sys, 'platform', 'win32'))
        self.enterContext(patch.object(b2.platform, 'machine', return_value='AMD64'))
        self.ls = self.enterContext(patch.object(b2.subprocess, 'check_output'))
        self.enterContext(redirect_stdout(StringIO()))
        self.extra = {CODEC + '/build.mcpp', 'src/image-codec/extra.cpp', 'packages/other/mcpp.toml'}
        self.files = b2.REQUIRED | self.extra | {LEAF, *UNITS}
        for name in self.files:
            path = self.root / name
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_text('unused', encoding='utf8')

    def configure(self, split, renderer, leaf=PACKAGE):
        members = sorted(b2.MEMBERS | ({CODEC} if split else set()))
        config = ('[workspace]\nmembers = [\n' + ''.join(f'    "{m}",\n' for m in members)
                  + ']\n[workspace.package]\nmcpp = ">=2026.11.21.1"\n'
                    '[workspace.toolchain]\nwindows = "msvc@system"\n[workspace.build]\ncxx_runtime = "self-contained"')
        for path, value in [('mcpp.toml', config), (RENDERER, renderer), (LEAF, leaf)]:
            (self.root / path).write_text(value, encoding='utf8')
        self.ls.return_value = '\0'.join(self.files).encode()

    def test_stale_leaf_ignored_until_both_declarations_match(self):
        for split, renderer in [(False, LEGACY), (True, SPLIT)]:
            self.configure(split, renderer)
            output = self.root / 'build' / str(split)
            output.parent.mkdir(exist_ok=True)
            b2.prepare(self.root, output)
            members = tomllib.loads((output / 'mcpp.toml').read_text('utf8'))['workspace']['members']
            self.assertEqual(CODEC in members, split)
            self.assertEqual((output / LEAF).exists(), split)
            self.assertTrue(all((output / name).is_file() for name in UNITS))
            self.assertFalse(any((output / name).exists() for name in self.extra))

    def test_dependency_check_is_separate_from_source_copy_and_process_launch(self):
        policy = Path(b2.image_codec.__file__).read_text('utf8')
        self.assertLessEqual(len(policy.splitlines()), 60)
        for forbidden in ('subprocess', 'import os', 'import sys', 'import workspace', 'write_bytes('):
            self.assertNotIn(forbidden, policy)
        self.assertNotIn(CODEC, b2.MEMBERS)
        self.assertNotIn('src/image-codec', b2.SOURCE_DIRS)
        self.assertNotIn('include/cgpui/image-codec', b2.SOURCE_DIRS)

    def test_reject_unbound_dependency_or_different_sources_before_copy(self):
        output = self.root / 'build'
        for split, renderer, leaf in [
                (True, LEGACY, PACKAGE), (False, SPLIT, PACKAGE),
                (True, SPLIT.replace('../image-codec', '../other'), PACKAGE),
                (True, SPLIT.replace(EXCLUSIONS, ''), PACKAGE),
                (True, SPLIT, PACKAGE.replace('image-codec', 'another')),
                (True, SPLIT, PACKAGE.replace('image_decode_stb.cpp', 'unknown.cpp'))]:
            self.configure(split, renderer, leaf)
            with self.subTest(renderer=renderer, leaf=leaf), self.assertRaisesRegex(ValueError, 'image-codec'):
                b2.prepare(self.root, output)
            self.assertFalse(output.exists())
        self.configure(True, SPLIT)
        for item in [LEAF, *UNITS]:
            self.ls.return_value = '\0'.join(self.files - {item}).encode()
            with self.subTest(item=item), self.assertRaisesRegex(ValueError, item):
                b2.prepare(self.root, output)
            self.assertFalse(output.exists())


if __name__ == '__main__':
    unittest.main()
