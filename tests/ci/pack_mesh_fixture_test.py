"""S3 package ABI and rejection tests. CGPUI_TEST_EFFECT_TOOLS=1 also runs real tools."""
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
import pack_mesh as mesh
import shader_package as package


def vertex_reflection():
    def vector(width):
        return dict(kind='vector', elementCount=width, elementType=dict(scalarType='float32'))

    def io(semantic, width, kind, index):
        return dict(type=vector(width), semanticName=semantic, binding=dict(kind=kind, index=index))

    def structure(*fields):
        return dict(type=dict(fields=list(fields)))

    constants = structure(dict(name='v', type=dict(kind='array', elementCount=4, elementType=vector(4)),
                               binding=dict(kind='uniform', offset=0, size=64, elementStride=16)))
    push = dict(name='push_constants', type=dict(elementType=constants['type']),
                binding=dict(kind='pushConstantBuffer', index=0))
    inputs = structure(io('POSITION', 3, 'varyingInput', 0), io('COLOR', 4, 'varyingInput', 1))
    outputs = structure(dict(type=vector(4), semanticName='SV_POSITION'),
                        io('COLOR', 4, 'varyingOutput', 0))
    vertex = dict(name='vertex_main', stage='vertex', parameters=[inputs], result=outputs)
    return dict(entryPoints=[vertex], parameters=[push])


class MeshPackageTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.output = Path(folder.name) / 'mesh.cgmesh'
        self.meta = self.output.with_suffix('.cgmesh.json')
        self.source = Path(folder.name) / 'mesh.slang'
        self.tint = (ROOT / 'tests/meshes/tint.slang').read_bytes()
        self.source.write_bytes(self.tint)

    def test_envelope_and_includes(self):
        (self.source.parent / 'tint.slang').write_bytes(self.tint)
        self.source.write_bytes(b'#include "tint.slang"\n')
        stages = [bytes([tag]) * (32 + tag * 4) for tag in range(1, 5)]
        with (patch.object(package.shared, 'tool', return_value='slangc'),
              patch.object(package.shared, 'slangc_version', return_value='fixture'),
              patch.object(mesh, 'compile_stage', side_effect=stages)):
            mesh.build(self.source, self.output)
        data = self.output.read_bytes()
        meta = json.loads(self.meta.read_bytes())
        self.assertEqual(data[:8], b'CGMP\x01\0\0\0')
        self.assertEqual(meta['parameter_bytes'], 64)
        self.assertEqual(meta['package_sha256'], sha256(data).hexdigest())
        self.assertEqual(meta['dependencies']['tint.slang'], sha256(self.tint).hexdigest())
        self.assertEqual(meta['wrapper_sha256'], sha256(mesh.WRAPPER.read_bytes()).hexdigest())
        offset = 8
        for tag, stage in enumerate(stages, 1):
            self.assertEqual(unpack_from('<III', data, offset), (tag, len(stage), package.checksum(stage)))
            self.assertEqual(data[offset+12:offset+12+len(stage)], stage)
            self.assertEqual(meta['stages'][tag-1]['sha256'], sha256(stage).hexdigest())
            offset += 12 + len(stage)
        self.assertEqual(offset, len(data))

    def test_no_rectangle_output_or_external_includes(self):
        with self.assertRaises(ValueError):
            mesh.build(self.source, self.output.with_suffix('.cgeffect'))
        self.source.write_bytes(b'#include "../other.slang"\n')
        with self.assertRaises(ValueError):
            mesh.build(self.source, self.output)

    def test_binding_stride_and_stage_rejection(self):
        info = vertex_reflection()
        mesh.validate_reflection(info, 'spirv', 'vertex')
        for target, stage in [('spirv', 'fragment'), ('dxil', 'vertex')]:
            with self.assertRaises(ValueError):
                mesh.validate_reflection(info, target, stage)
        info['parameters'].append(dict(name='other'))
        with self.assertRaisesRegex(ValueError, 'resource bindings'):
            mesh.validate_reflection(info, 'spirv', 'vertex')
        info = vertex_reflection()
        info['parameters'][0]['type']['elementType']['fields'][0]['binding']['elementStride'] = 8
        with self.assertRaisesRegex(ValueError, 'push constants'):
            mesh.validate_reflection(info, 'spirv', 'vertex')

    def test_io_rejection(self):
        for change in (dict(binding=dict(kind='varyingInput', index=0)), dict(semanticIndex=1),
                       dict(semanticName='NORMAL')):
            info = vertex_reflection()
            info['entryPoints'][0]['parameters'][0]['type']['fields'][1].update(change)
            with self.assertRaisesRegex(ValueError, 'COLOR'):
                mesh.validate_reflection(info, 'spirv', 'vertex')
        info = vertex_reflection()
        info['entryPoints'][0]['result']['type']['fields'][0]['type']['elementCount'] = 3
        with self.assertRaisesRegex(ValueError, 'SV_POSITION'):
            mesh.validate_reflection(info, 'spirv', 'vertex')

    def test_spirv_requires_shader_only_and_no_extensions(self):
        shader = [0] * 5 + [0x20011, 1]
        # OpExtInstImport GLSL.std.450 is not an OpExtension. Neither
        # capability-looking literals nor the extension opcode are features.
        mesh.check_spirv('vertex', shader + [0x6000b, 1, 0x4c534c47, 0x6474732e, 0x3035342e, 0,
                                             0x30000, 0x20011, 10])
        for extra in ([0x20011, 10], [0x20011, 11], [0x20011, 63], [0x2000a, 0],
                      [0x10011], [0x20011], [0]):
            with self.assertRaises(ValueError):
                mesh.check_spirv('vertex', shader + extra)
        with self.assertRaises(ValueError):
            mesh.check_spirv('fragment', [0] * 5)

    def test_dxil_rejects_optional_flags(self):
        def chunk(size, flags):
            return bytes(28) + pack('<II4sIQ', 1, 36, b'SFI0', size, flags)

        mesh.check_dxil('vertex', chunk(8, 0))
        for size, flags in [(4, 0), (12, 0), (8, 1), (8, 1 << 63)]:
            with self.assertRaises(ValueError):
                mesh.check_dxil('vertex', chunk(size, flags))

    @unittest.skipUnless(os.environ.get('CGPUI_TEST_EFFECT_TOOLS') == '1', 'requires Slang SDK')
    def test_real_optional_features_are_not_a_portable_program(self):
        compiler = package.shared.tool('SLANGC', 'slangc')
        folder = self.source.parent
        self.source.write_bytes(mesh.WRAPPER.read_bytes())
        for snippet in (
                b'double n = double(color.x) * double(params.v[1].y); '
                b'return float4(float(n + double(params.v[2].z)), color.yzw);',
                b'uint64_t n = uint64_t(asuint(color.x)) * uint64_t(asuint(params.v[1].x)); '
                b'return float4(float(n >> 32), color.yzw);',
                b'return WaveActiveSum(color);'):
            (folder / 'user_mesh.slang').write_bytes(self.tint.replace(b'return color * params.v[1];', snippet))
            for target, reason in [('dxil', 'SFI0'), ('spirv', 'OpCapability')]:
                with self.subTest(snippet=snippet, target=target), self.assertRaisesRegex(ValueError, reason):
                    mesh.compile_stage(folder, compiler, target, 'fragment')

    @unittest.skipUnless(os.environ.get('CGPUI_TEST_EFFECT_TOOLS') == '1', 'requires Slang SDK')
    def test_real_program_switch_and_last_good(self):
        def hashes():
            mesh.build(self.source, self.output)
            stages = json.loads(self.meta.read_bytes())['stages']
            self.assertEqual([(s['target'], s['entry']) for s in stages],
                             [(t, e) for t in ('dxil', 'spirv') for e in ('vertex_main', 'fragment_main')])
            return [s['sha256'] for s in stages]

        original = hashes()
        self.source.write_bytes((ROOT / 'tests/meshes/swap.slang').read_bytes())
        changed = hashes()
        for before, after in zip(original, changed):
            self.assertNotEqual(before, after)
        good = self.output.read_bytes(), self.meta.read_bytes()
        self.source.write_bytes(b'Texture2D<float4> extra;\n' + self.tint.replace(
            b'return color *', b'return extra.Load(int3(0, 0, 0)) *'))
        with self.assertRaisesRegex(ValueError, 'resource bindings'):
            mesh.build(self.source, self.output)
        self.source.write_bytes(self.tint.replace(b'mesh_fragment', b'missing_fragment'))
        with self.assertRaises(SystemExit):
            mesh.build(self.source, self.output)
        self.assertEqual((self.output.read_bytes(), self.meta.read_bytes()), good)


if __name__ == '__main__':
    unittest.main()
