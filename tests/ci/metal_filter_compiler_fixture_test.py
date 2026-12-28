"""Exercise Metal pack selection and drift detection without running a compiler."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import compile_shaders as shaders

METAL = 'src/renderer/metal'
S2 = {'cgpui_filter_vertex', 'cgpui_filter_fragment'}
G1 = {'cgpui_scene_vertex', 'cgpui_scene_fragment'}
UI = {'cgpui_vertex', 'cgpui_solid_fragment', 'cgpui_rounded_fragment',
      'cgpui_glyph_fragment', 'cgpui_image_fragment', 'cgpui_box_shadow_vertex',
      'cgpui_box_shadow_fragment', 'cgpui_backdrop_fragment'}


class MetalFilterCompiler(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.generated = self.root / METAL / 'generated'
        sources = self.root / METAL / 'shaders'
        sources.mkdir(parents=True)
        for pack in ('metal', 'scene', 'filter'):
            (sources / f'cgpui_{pack}.slang').write_bytes(f'// {pack}\n'.encode())

    def invoke(self, *options):
        log = StringIO()
        self.entries = []

        def compile_one(compiler, source, entry, stage, flags, output):
            pack = 'filter' if entry in S2 else 'scene' if entry in G1 else 'metal'
            self.assertEqual(source, f'{METAL}/shaders/cgpui_{pack}.slang')
            self.assertEqual(stage, 'vertex' if entry.endswith('_vertex') else 'fragment')
            self.assertEqual(flags[flags.index('-target') + 1], 'metal')
            self.entries.append(entry)
            output.write_bytes(f'// fixture {entry}\n'.encode())

        with (patch.object(sys, 'argv', ['compile_shaders.py', '--metal', *options]),
              patch.object(shaders, 'REPO', self.root),
              patch.object(shaders, 'tool', return_value='slangc') as tool,
              patch.object(shaders, 'slangc_version', return_value='fixture'),
              patch.object(shaders, 'compile_one', side_effect=compile_one),
              patch.object(shaders.subprocess, 'run', side_effect=AssertionError('unexpected subprocess')),
              redirect_stdout(log)):
            status = shaders.main()
            tool.assert_called_once_with('SLANGC', 'slangc')
        return status, log.getvalue().splitlines()

    def verify_selection(self, expected, *options):
        status, log = self.invoke(*options)
        self.assertEqual(status, 0)
        self.assertCountEqual(self.entries, expected)
        self.assertCountEqual(log, [f'wrote: {METAL}/generated/{entry}.metal' for entry in expected])
        self.assertEqual({path.stem for path in self.generated.glob('*.metal')}, expected)
        for entry in expected:
            output = (self.generated / f'{entry}.metal').read_text('utf-8')
            pack = 'filter' if entry in S2 else 'scene' if entry in G1 else 'metal'
            self.assertIn(f'// source {METAL}/shaders/cgpui_{pack}.slang fnv1a64 ', output)
            self.assertIn(f'// fixture {entry}\n', output)

    def test_filter_only(self):
        self.verify_selection(S2, '--filter')

    def test_scene_only(self):
        self.verify_selection(G1, '--scene')

    def test_all_metal(self):
        self.verify_selection(UI | G1 | S2)

    def test_incompatible_flags(self):
        for options, message in [(('--filter', '--scene'), '--filter cannot be combined with --scene'),
                                 (('--dxil',), '--metal and --dxil are mutually exclusive')]:
            with (self.subTest(options=options), self.assertRaisesRegex(SystemExit, message),
                  patch.object(shaders, 'outputs', side_effect=AssertionError('unexpected compilation'))):
                self.invoke(*options)
        self.assertFalse(self.generated.exists())

    def test_check_refuses_drift_and_missing_without_writing(self):
        self.verify_selection(S2, '--filter')
        self.assertEqual(self.invoke('--filter', '--check'), (0, []))
        vertex = self.generated / 'cgpui_filter_vertex.metal'
        fragment = self.generated / 'cgpui_filter_fragment.metal'
        vertex.write_bytes(b'edited')
        fragment.unlink()
        status, log = self.invoke('--filter', '--check')
        self.assertEqual(status, 1)
        self.assertCountEqual(log, [f'stale: {METAL}/generated/{entry}.metal' for entry in S2])
        self.assertEqual(vertex.read_bytes(), b'edited')
        self.assertFalse(fragment.exists())


if __name__ == '__main__':
    unittest.main()
