"""Tests for the application-only S1 package; GPU probes run separately."""
from hashlib import sha256
import json
import os
from pathlib import Path
from struct import unpack_from
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts' / 'dev'))
import pack_effect as pack


class PackageTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        root = Path(folder.name)
        self.output = root / 'test.cgeffect'
        self.meta = root / 'test.cgeffect.json'
        self.source = root / 'test.slang'
        self.source.write_bytes((ROOT / 'examples/component_lab/effects/progress.slang').read_bytes())

    def test_stage_order_sizes_checksums_and_source_hash(self):
        stages = [bytes([tag]) * (32 + tag * 4) for tag in range(1, 5)]
        with (patch.object(pack.shared, 'tool', return_value='slangc'),
              patch.object(pack.shared, 'slangc_version', return_value='fixture'),
              patch.object(pack, 'compile_stage', side_effect=stages)):
            pack.build(self.source, self.output)
        data = self.output.read_bytes()
        self.assertEqual(data[:8], b'CGEF\x01\0\0\0')
        self.assertEqual(pack.checksum(b'hello'), 0x4f9f2cab)
        manifest = json.loads(self.meta.read_bytes())
        self.assertEqual(manifest['parameter_bytes'], 128)
        self.assertEqual(manifest['package_sha256'], sha256(data).hexdigest())
        self.assertEqual(manifest['source_sha256'], sha256(self.source.read_bytes()).hexdigest())
        offset = 8
        for tag, stage in enumerate(stages, 1):
            header = unpack_from('<III', data, offset)
            self.assertEqual(header, (tag, len(stage), pack.checksum(stage)))
            offset += 12
            self.assertEqual(data[offset:offset + len(stage)], stage)
            offset += len(stage)
        self.assertEqual(len(data), offset)

    def test_failure_does_not_publish_partial_stages(self):
        self.output.write_bytes(b'last good')
        self.meta.write_bytes(b'old metadata')
        with (patch.object(pack.shared, 'tool', return_value='slangc'),
              patch.object(pack.shared, 'slangc_version', return_value='fixture'),
              patch.object(pack, 'compile_stage', side_effect=[b'ok', SystemExit(1)]),
              self.assertRaises(SystemExit)):
            pack.build(self.source, self.output)
        self.assertEqual(self.output.read_bytes(), b'last good')
        self.assertEqual(self.meta.read_bytes(), b'old metadata')

    def test_rejects_external_dependencies_and_wrong_output(self):
        with self.assertRaises(ValueError):
            pack.build(self.source, self.source)
        for src in ('#include "other.slang"', 'import other;', '/* x */ #define x 1',
                    'float2 size = push_constants.framebuffer_size;'):
            self.source.write_text(src, encoding='utf-8')
            with self.assertRaises(ValueError):
                pack.build(self.source, self.output)

    def test_reflection_rejects_extra_bindings_and_wrong_stage(self):
        info = dict(entryPoints=[dict(name='vertex_main', stage='vertex')],
                    parameters=[dict(name='push_constants',
                                     binding=dict(kind='constantBuffer', index=0),
                                     type=dict(elementType=dict(fields=[dict(binding=dict(size=8))])))])
        pack.validate_reflection(info, 'dxil', 'vertex')
        for target, stage in [('spirv', 'vertex'), ('dxil', 'fragment')]:
            with self.assertRaises(ValueError):
                pack.validate_reflection(info, target, stage)
        info['parameters'].append(dict(name='image'))
        with self.assertRaises(ValueError):
            pack.validate_reflection(info, 'dxil', 'vertex')

    @unittest.skipUnless(os.environ.get('CGPUI_TEST_EFFECT_TOOLS') == '1', 'requires Slang SDK')
    def test_real_compilers_and_bad_inputs(self):
        pack.build(self.source, self.output)
        good = self.output.read_bytes()
        self.assertEqual(len(json.loads(self.meta.read_bytes())['stages']), 4)
        self.source.write_text('float4 effect(', encoding='utf-8')
        with self.assertRaises(SystemExit):
            pack.build(self.source, self.output)
        self.source.write_text('Texture2D<float4> extra;\n'
                               'float4 effect(EffectInput i, EffectParams p) {'
                               ' return extra.Load(int3(0,0,0)); }', encoding='utf-8')
        with self.assertRaisesRegex(ValueError, 'resource bindings'):
            pack.build(self.source, self.output)
        self.assertEqual(self.output.read_bytes(), good)


if __name__ == '__main__':
    unittest.main()
