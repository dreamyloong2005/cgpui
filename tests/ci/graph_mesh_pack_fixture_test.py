"""S5 package and binding checks. CGPUI_TEST_EFFECT_TOOLS=1 runs the Slang toolchain."""
from hashlib import sha256
import json
import os
from pathlib import Path
from struct import pack, unpack_from
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/dev'))
import pack_graph_mesh as graph
import shader_package as package

TOOLS = os.environ.get('CGPUI_TEST_EFFECT_TOOLS') == '1'
SAMPLES = ROOT / 'tests/render_graph'


class GraphMeshPack(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.source = self.folder / 'graph.slang'
        self.output = self.source.with_suffix('.cggraph')
        self.meta = self.output.with_suffix('.cggraph.json')
        self.copy = (SAMPLES / 'copy.slang').read_bytes()
        self.source.write_bytes(self.copy)

    def test_envelope_and_receipt(self):
        self.source.write_bytes(b'#include "copy.slang"\n')
        (self.folder / 'copy.slang').write_bytes(self.copy)
        stages = [bytes([i]) * (32 + i * 4) for i in range(1, 5)]
        with (patch.object(package.shared, 'tool', return_value='slangc'),
              patch.object(package.shared, 'slangc_version', return_value='fixture'),
              patch.object(graph, 'compile_stage', side_effect=stages)):
            graph.build(self.source, self.output)
        meta = json.loads(self.meta.read_bytes())
        data = self.output.read_bytes()
        self.assertEqual(data[:8], pack('<4sI', b'CGGM', 1))
        self.assertEqual(meta['parameter_bytes'], 64)
        self.assertEqual(meta['wrapper_sha256'], sha256(graph.WRAPPER.read_bytes()).hexdigest())
        self.assertEqual(meta['dependencies']['copy.slang'], sha256(self.copy).hexdigest())
        self.assertEqual(meta['package_sha256'], sha256(data).hexdigest())
        self.assertEqual([(s['target'], s['entry']) for s in meta['stages']],
                         [(t, s + '_main') for t in ('dxil', 'spirv') for s in ('vertex', 'fragment')])
        offset = 8
        for i, stage in enumerate(stages, 1):
            self.assertEqual(unpack_from('<III', data, offset), (i, len(stage), package.checksum(stage)))
            self.assertEqual(meta['stages'][i-1]['sha256'], sha256(stage).hexdigest())
            self.assertEqual(data[offset+12:offset+12+len(stage)], stage)
            offset += 12 + len(stage)
        self.assertEqual(offset, len(data))

    def test_only_wrapper_can_read_upstream_image(self):
        with self.assertRaises(ValueError):
            graph.build(self.source, self.output.with_suffix('.cgmesh'))
        self.source.write_bytes(b'#include "../outside.slang"\n')
        with self.assertRaises(ValueError):
            graph.build(self.source, self.output)
        self.source.write_bytes(b'#include "nested.slang"\n')
        (self.folder / 'nested.slang').write_bytes(self.copy.replace(
            b'source * color', b'graph_source.Load(int3(1,2,0)) * color'))
        with self.assertRaisesRegex(ValueError, 'reserved S5'):
            graph.build(self.source, self.output)

    def test_final_dxil_table(self):
        cbv, srv = (2, 0, 0, 0, 13), (3, 0, 0, 0, 2)

        def shader(*resources, stage=0, stride=24):
            table = pack('<I24xB23xI', 48, stage, len(resources))
            if resources:
                table += pack('<I', stride) + b''.join(pack('<5I4x', *row) for row in resources)
            return bytes(28) + pack('<II4sI', 1, 36, b'PSV0', len(table)) + table

        for resources in ((), (cbv,)):
            graph.check_dxil('vertex', shader(*resources, stage=1))
            graph.check_dxil('fragment', shader(*resources, srv))
        for bad in (shader(), shader(cbv), shader(srv, stage=1), shader(srv, stride=32), shader(srv, srv),
                    shader((3, 1, 0, 0, 2)), shader((3, 0, 1, 1, 2)), shader((3, 0, 0, 0, 4)),
                    shader((6, 0, 0, 0, 2)), shader(srv)[:-4]):
            with self.assertRaises(ValueError):
                graph.check_dxil('fragment', bad)
        with self.assertRaises(ValueError):
            graph.check_dxil('vertex', shader(srv, stage=1))

    def test_final_spirv_texture_and_fetch(self):
        def shader(stage=4, slot=0, space=0, sampled=1, dim=1, lod=0):
            words = [0]*5 + [0x20011, 1, 0x5000f, stage, 1, 0x6e69616d, 0]
            return words + [0x40047, 2, 33, slot, 0x40047, 2, 34, space,
                            0x90019, 3, 4, dim, 2, 0, 0, sampled, 0,
                            0x4003b, 5, 2, 0, 0x4002b, 6, 7, lod, 0x7005f, 8, 9, 10, 11, 2, 7]

        graph.check_spirv('fragment', shader())
        graph.check_spirv('vertex', shader(stage=0)[:12])
        for bad in (shader(stage=0), shader(slot=1), shader(space=1), shader(sampled=2), shader(dim=2),
                    shader(lod=1), shader()[:-7], shader() + [0x2001a, 12], shader() + [0x20011, 10]):
            with self.assertRaises(ValueError):
                graph.check_spirv('fragment', bad)
        with self.assertRaises(ValueError):
            graph.check_spirv('vertex', shader(stage=0))

    @unittest.skipUnless(TOOLS, 'requires Slang SDK')
    def test_real_program_switch_and_last_good(self):
        def hashes():
            graph.build(self.source, self.output)
            return [s['sha256'] for s in json.loads(self.meta.read_bytes())['stages']]

        original = hashes()
        self.source.write_bytes((SAMPLES / 'swap.slang').read_bytes())
        changed = hashes()
        self.assertEqual(original[::2], changed[::2])
        for a, b in zip(original[1::2], changed[1::2]):
            self.assertNotEqual(a, b)
        good = self.output.read_bytes(), self.meta.read_bytes()
        self.source.write_bytes(b'Texture2D<float4> extra;\n' + self.copy.replace(
            b'source * color', b'source * extra.Load(int3(0,0,0))'))
        with self.assertRaisesRegex(ValueError, 'resource bindings'):
            graph.build(self.source, self.output)
        self.source.write_bytes((ROOT / 'tests/meshes/tint.slang').read_bytes())
        with self.assertRaises(SystemExit):
            graph.build(self.source, self.output)
        self.assertEqual((self.output.read_bytes(), self.meta.read_bytes()), good)

    @unittest.skipUnless(TOOLS, 'requires Slang SDK')
    def test_real_stage_use_layout_and_features(self):
        compiler = package.shared.tool('SLANGC', 'slangc')
        wrapper = graph.WRAPPER.read_bytes()
        for target in package.TARGETS:
            for stage, program, transport, reason in [
                ('vertex', self.copy.replace(b'= input.color;', b'= graph_source.Load(int3(0,0,0));'),
                 wrapper, 'fragment stage'),
                ('fragment', self.copy.replace(b'source * color', b'color'),
                 wrapper, 'fragment stage|DXIL bindings|SPIR-V texture'),
                ('fragment', self.copy.replace(b'source * color', b'WaveActiveSum(source) * color'),
                 wrapper, 'SFI0|OpCapability'),
                ('fragment', self.copy, wrapper.replace(b'v[4]', b'v[5]'), 'push constants'),
                ('vertex', self.copy, wrapper.replace(b'COLOR0', b'COLOR1'), 'COLOR'),
                ('fragment', self.copy, wrapper.replace(b'binding(0,0)', b'binding(1,0)').replace(
                    b'register(t0', b'register(t1'), 'slot 0'),
            ]:
                (self.folder / graph.WRAPPER.name).write_bytes(transport)
                (self.folder / 'user_graph_mesh.slang').write_bytes(program)
                with self.subTest(target=target, reason=reason), self.assertRaisesRegex(ValueError, reason):
                    graph.compile_stage(self.folder, compiler, target, stage)


if __name__ == '__main__':
    unittest.main()
