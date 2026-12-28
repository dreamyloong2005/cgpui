"""S3 single-backend compilation and Metal transport, without a graphics device."""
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
sys.path.insert(0, str(ROOT / 'scripts/dev'))
import mesh_metal as metal
import pack_mesh as mesh
import shader_package as package

HEADER = b'#include <metal_stdlib>\n'
VS = (HEADER + b'[[vertex]] V vertex_main(uint id [[vertex_id]], uint4 mesh_layout_1 [[buffer(2)]], '
      b'V mesh_vertices_1 [[buffer(0)]], U mesh_uniforms_1 [[buffer(1)]]) {}')
PS = HEADER + b'[[fragment]] float4 fragment_main(U mesh_uniforms_1 [[buffer(0)]]) {}\n'


def reflection(stage):
    def vector(scalar):
        return dict(kind='vector', elementCount=4, elementType=dict(kind='scalar', scalarType=scalar))

    field = dict(name='v', type=dict(kind='array', elementCount=4, elementType=vector('float32'), uniformStride=16),
                 binding=dict(kind='uniform', offset=0, size=64, elementStride=16))
    uniforms = dict(name='mesh_uniforms', type=dict(kind='constantBuffer', elementType=dict(fields=[field])))
    vertices = dict(name='mesh_vertices', type=dict(kind='resource', baseShape='structuredBuffer',
                                                   resultType=dict(kind='scalar', scalarType='float32')))
    layout = dict(name='mesh_layout', type=dict(kind='constantBuffer', elementType=vector('uint32')))
    params = [vertices, uniforms, layout] if stage == 'vertex' else [uniforms]
    for i, param in enumerate(params):
        param['bindings'] = [dict(kind='constantBuffer', index=i), dict(kind='descriptorTableSlot', index=i)]
    return dict(entryPoints=[dict(name=stage + '_main', stage=stage)], parameters=params)


class MeshTargetTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.source = ROOT / 'tests/meshes/tint.slang'
        self.output = self.root / 'demo.cgmesh'
        self.meta = self.root / 'demo.cgmesh.json'

    def check_package(self, target):
        data = self.output.read_bytes()
        meta = json.loads(self.meta.read_bytes())
        key = ('dxil', 'spirv', 'metal')[target - 1]
        self.assertEqual(unpack_from('<4sII', data), (b'CGMP', 2, target))
        self.assertEqual((meta['abi'], meta['target_id'], meta['parameter_bytes']), (2, target, 64))
        flags = metal.FLAGS if key == 'metal' else package.TARGETS[key]
        self.assertEqual(meta['flags'], {key: flags})
        wrapper = metal.WRAPPER if key == 'metal' else mesh.WRAPPER
        self.assertEqual(meta['wrapper_sha256'], sha256(wrapper.read_bytes()).hexdigest())
        self.assertEqual(meta['source_sha256'], sha256(self.source.read_bytes()).hexdigest())
        self.assertEqual(meta['package_sha256'], sha256(data).hexdigest())
        offset = 12
        self.assertEqual(len(meta['stages']), 2)
        for row, name in zip(meta['stages'], ('vertex', 'fragment')):
            tag, size, checksum = unpack_from('<III', data, offset)
            self.assertEqual(tag, 2 * target - int(name == 'vertex'))
            self.assertEqual(size % 4, 0)
            offset += 12
            stage = data[offset:offset + size]
            self.assertEqual(len(stage), size)
            self.assertEqual(package.checksum(stage), checksum)
            self.assertEqual(row, dict(tag=tag, size=size, entry=name + '_main', target=key,
                                       sha256=sha256(stage).hexdigest()))
            if key == 'metal':
                self.assertEqual(stage, metal.source_bytes(stage, name))
            offset += size
        self.assertEqual(len(data), offset)

    def write_msl(self, compiler, wrapper, entry, stage, flags, output):
        self.assertEqual(Path(wrapper).read_bytes(), metal.WRAPPER.read_bytes())
        self.assertEqual(entry, stage + '_main')
        self.assertEqual(flags[:-2], [*package.shared.METAL_FLAGS, f'-DCGPUI_MESH_VERTEX={int(stage == "vertex")}'])
        self.assertEqual(flags[-2], '-reflection-json')
        Path(flags[-1]).write_text(json.dumps(reflection(stage)))
        output.write_bytes(VS if stage == 'vertex' else PS)

    def test_compile_only_the_requested_backend(self):
        with (patch.object(package.shared, 'tool', return_value='slangc'),
              patch.object(package.shared, 'slangc_version', return_value='fixture'),
              patch.object(package.shared, 'compile_one', side_effect=self.write_msl) as compile_one,
              patch.object(package, 'compile_stage', return_value=bytes(32)) as binary,
              patch.object(mesh, 'check_dxil') as dxil, patch('builtins.print')):
            for target, backend in enumerate(('dx12', 'vulkan', 'metal'), 1):
                mesh.main([str(self.source), '-o', str(self.output), '--target', backend])
                self.check_package(target)
            self.assertEqual([c.args[2] for c in binary.call_args_list], ['dxil'] * 2 + ['spirv'] * 2)
            for call in binary.call_args_list:
                self.assertIs(call.kwargs['check_spirv'], mesh.check_spirv)
            self.assertEqual(dxil.call_count, 2)
            self.assertEqual(compile_one.call_count, 2)
            mesh.build(self.source, self.output)
            self.assertEqual(self.output.read_bytes()[:8], b'CGMP\x01\0\0\0')
            self.assertEqual([c.args[2] for c in binary.call_args_list[4:]], ['dxil'] * 2 + ['spirv'] * 2)
            self.assertEqual(compile_one.call_count, 2)

    def test_reject_invalid_targets_before_compilation(self):
        with patch.object(package.shared, 'tool', side_effect=AssertionError), patch('sys.stderr'):
            for args in [('--target', 'auto'), ('--tar', 'metal')]:
                with self.assertRaises(SystemExit):
                    mesh.main([str(self.source), '-o', str(self.output), *args])
            with self.assertRaises(ValueError):
                mesh.build(self.source, self.output, target='auto')
            for magic, ident in [(b'CGMP', 2), (b'CGGM', 2), (b'CGCP', 3), (b'NONE', 3)]:
                with self.assertRaises(ValueError):
                    package.build_snapshot('test.slang', {}, self.output, wrapper=metal.WRAPPER,
                                           include='user_mesh.slang', magic=magic, parameter_bytes=64,
                                           compile_stage=mesh.compile_stage, targets={'metal': metal.FLAGS},
                                           single_target=ident)

    def test_msl_transport_and_extra_bindings(self):
        for stage, source in (('vertex', VS), ('fragment', PS)):
            for i in range(4):
                data = source + b'\n' * i
                self.assertEqual(metal.source_bytes(data, stage), data + b' ' * (-len(data) % 4))
            for bad in (source[1:], source + b'\0', source + b'\xff', source.replace(b'_main', b'_other'),
                        source.replace(b'buffer(0)', b'buffer(1)'), source + b'[[texture(0)]]',
                        source + b'[[sampler(1)]]', source + b'[[vertex_id]]', source + b'[[kernel]]',
                        source + b' ' * package.MAX_STAGE, PS if stage == 'vertex' else VS):
                with self.assertRaises(ValueError):
                    metal.source_bytes(bad, stage)
            info = reflection(stage)
            info['parameters'].append(dict(name='image'))
            with self.assertRaisesRegex(ValueError, 'resource bindings'):
                metal.validate_reflection(info, stage)
        for token in (b'[[vertex_id]]', b'[[buffer(1)]]', b'[[buffer(2)]]'):
            with self.assertRaises(ValueError):
                metal.source_bytes(VS.replace(token, b''), 'vertex')

    def test_metal_reflection_layout(self):
        info = reflection('vertex')
        info['parameters'][1]['type']['elementType']['fields'][0]['type']['uniformStride'] = 8
        with self.assertRaisesRegex(ValueError, 'uniform layout'):
            metal.validate_reflection(info, 'vertex')
        with self.assertRaisesRegex(ValueError, 'bindings'):
            metal.source_bytes(VS.replace(b'mesh_layout_1', b'mesh_vertices_1').replace(
                b'mesh_vertices_1 [[buffer(0)', b'mesh_layout_1 [[buffer(0)'), 'vertex')
        info = reflection('fragment')
        info['parameters'][0]['type']['elementType']['fields'][0]['binding']['elementStride'] = 8
        with self.assertRaisesRegex(ValueError, 'uniform layout'):
            metal.validate_reflection(info, 'fragment')
        info = reflection('vertex')
        info['parameters'][0]['type']['resultType']['scalarType'] = 'uint32'
        with self.assertRaisesRegex(ValueError, 'vertex buffer layout'):
            metal.validate_reflection(info, 'vertex')
        info = reflection('vertex')
        info['parameters'][2]['type']['elementType']['elementCount'] = 3
        with self.assertRaisesRegex(ValueError, 'vertex buffer layout'):
            metal.validate_reflection(info, 'vertex')

    def test_unused_uniforms_require_reflected_elision(self):
        for stage, source in [('vertex', VS.replace(b'[[buffer(1)]]', b'')),
                              ('fragment', PS.replace(b'[[buffer(0)]]', b''))]:
            info = reflection(stage)
            for used in [None, 1, 0]:
                info['entryPoints'][0]['bindings'] = [dict(name='mesh_uniforms', bindings=[
                    dict(kind='constantBuffer', used=used), dict(kind='descriptorTableSlot', used=used)])]
                unused = metal.validate_reflection(info, stage)
                if used == 0:
                    self.assertTrue(metal.source_bytes(source, stage, unused_uniforms=unused))
                else:
                    with self.assertRaises(ValueError):
                        metal.source_bytes(source, stage, unused_uniforms=unused)

    def test_reserved_transport_in_include_keeps_last_good(self):
        source = self.root / 'main.slang'
        source.write_bytes(b'#include "part.slang"\n')
        self.output.write_bytes(b'old')
        self.meta.write_bytes(b'meta')
        for token in (b'mesh_vertices', b'mesh_uniforms', b'mesh_layout', b'CGPUI_MESH_VERTEX'):
            (self.root / 'part.slang').write_bytes(token)
            with patch.object(package.shared, 'tool', side_effect=AssertionError), self.assertRaises(ValueError):
                mesh.build(source, self.output, target='metal')
            self.assertEqual((self.output.read_bytes(), self.meta.read_bytes()), (b'old', b'meta'))
            metal.check_sources({source: b'/* ' + token + b' */'})

    def test_bad_fragment_keeps_last_good(self):
        with (patch.object(package.shared, 'tool', return_value='slangc'),
              patch.object(package.shared, 'slangc_version', return_value='fixture'),
              patch.object(package.shared, 'compile_one', side_effect=self.write_msl)):
            mesh.build(self.source, self.output, target='metal')
            good = self.output.read_bytes(), self.meta.read_bytes()
            with patch(__name__ + '.PS', PS + b'[[texture(0)]]'), self.assertRaisesRegex(ValueError, 'bindings'):
                mesh.build(ROOT / 'tests/meshes/swap.slang', self.output, target='metal')
            self.assertEqual((self.output.read_bytes(), self.meta.read_bytes()), good)

    @unittest.skipUnless(os.environ.get('CGPUI_TEST_EFFECT_TOOLS') == '1', 'requires Slang SDK')
    def test_real_single_backend_compilers(self):
        for target, backend in enumerate(('dx12', 'vulkan', 'metal'), 1):
            mesh.build(self.source, self.output, target=backend)
            self.check_package(target)

    @unittest.skipUnless(os.environ.get('CGPUI_TEST_EFFECT_TOOLS') == '1', 'requires Slang SDK')
    def test_real_metal_unused_params(self):
        source = self.root / 'plain.slang'
        source.write_bytes(self.source.read_bytes().replace(b' + params.v[0].xy', b'').replace(
            b' * params.v[1]', b''))
        self.assertNotIn(b'params.', source.read_bytes())
        mesh.build(source, self.output, target='metal')
        self.assertEqual(unpack_from('<4sII', self.output.read_bytes()), (b'CGMP', 2, 3))


if __name__ == '__main__':
    unittest.main()
