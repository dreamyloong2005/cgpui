"""S5 direct v2 compilation and the single fragment texture contract."""
from hashlib import sha256
import json
import os
from pathlib import Path
from struct import unpack_from
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from mesh_target_fixture_test import HEADER, VS, reflection as mesh_reflection

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/dev'))
import graph_mesh_metal as metal
import pack_graph_mesh as graph
import shader_package as package

PS = (HEADER + b'[[fragment]] float4 fragment_main(float4 position_0 [[position]], '
      b'texture2d<float, access::sample> graph_source_1 [[texture(0)]], U mesh_uniforms_1 [[buffer(0)]]) {\n'
      b'    int3 _S3 = int3(int2(uint2(position_0.xy)), int(0));\n'
      b'    return (graph_source_1).read(vec<uint,2>(((_S3)).xy), uint(((_S3)).z));\n}\n')


def reflection(stage):
    info = mesh_reflection(stage)
    if stage == 'vertex':
        # copy.slang uses the mesh layout and vertices but ignores vertex uniforms.
        slots = info['parameters'][1]['bindings']
        entry = dict(name='mesh_uniforms', bindings=[dict(slot, used=0) for slot in slots])
    else:
        texel = dict(kind='vector', elementCount=4, elementType=dict(kind='scalar', scalarType='float32'))
        shape = dict(kind='resource', baseShape='texture2D', resultType=texel)
        slots = [dict(kind='shaderResource', index=0), dict(kind='descriptorTableSlot', index=0)]
        info['parameters'].append(dict(name='graph_source', bindings=slots, type=shape))
        entry = dict(name='graph_source', bindings=[dict(slot, used=1) for slot in slots])
    info['entryPoints'][0]['bindings'] = [entry]
    return info


class GraphMeshTargetTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.source = ROOT / 'tests/render_graph/copy.slang'
        self.output = self.root / 'demo.cggraph'
        self.meta = self.root / 'demo.cggraph.json'

    def check_package(self, target):
        data = self.output.read_bytes()
        meta = json.loads(self.meta.read_bytes())
        key = ('dxil', 'spirv', 'metal')[target - 1]
        self.assertEqual(unpack_from('<4sII', data), (b'CGGM', 2, target))
        self.assertEqual((meta['abi'], meta['target_id'], meta['parameter_bytes']), (2, target, 64))
        flags = metal.FLAGS if key == 'metal' else package.TARGETS[key]
        self.assertEqual(meta['flags'], {key: flags})
        wrapper = metal.WRAPPER if key == 'metal' else graph.WRAPPER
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
                self.assertEqual(stage, metal.source_bytes(stage, name, unused_uniforms=name == 'vertex'))
                self.assertEqual(stage.count(b'[[texture(0)]]'), int(name == 'fragment'))
                self.assertNotIn(b'[[sampler(', stage)
            offset += size
        self.assertEqual(len(data), offset)

    def write_msl(self, compiler, wrapper, entry, stage, flags, output):
        self.assertEqual(Path(wrapper).read_bytes(), metal.WRAPPER.read_bytes())
        self.assertEqual(entry, stage + '_main')
        self.assertEqual(flags[:-2], [*package.shared.METAL_FLAGS, f'-DCGPUI_MESH_VERTEX={int(stage == "vertex")}'])
        self.assertEqual(flags[-2], '-reflection-json')
        Path(flags[-1]).write_text(json.dumps(reflection(stage)))
        output.write_bytes(VS.replace(b', U mesh_uniforms_1 [[buffer(1)]]', b'') if stage == 'vertex' else PS)

    def mock_tools(self):
        self.enterContext(patch.object(package.shared, 'tool', return_value='slangc'))
        self.enterContext(patch.object(package.shared, 'slangc_version', return_value='fixture'))
        return self.enterContext(patch.object(package.shared, 'compile_one', side_effect=self.write_msl))

    def test_compile_only_the_requested_backend(self):
        compile_one = self.mock_tools()
        with (patch.object(package, 'compile_stage', return_value=bytes(32)) as binary,
              patch.object(graph, 'check_dxil') as dxil, patch('builtins.print')):
            for target, backend in enumerate(('dx12', 'vulkan', 'metal'), 1):
                graph.main([str(self.source), '-o', str(self.output), '--target', backend])
                self.check_package(target)
            self.assertEqual([c.args[2] for c in binary.call_args_list], ['dxil'] * 2 + ['spirv'] * 2)
            for call in binary.call_args_list:
                self.assertIs(call.args[5], graph.validate_reflection)
                self.assertIs(call.kwargs['check_spirv'], graph.check_spirv)
            self.assertEqual(dxil.call_count, 2)
            self.assertEqual(compile_one.call_count, 2)

    def test_fragment_texture_and_mip(self):
        for i in range(4):
            data = PS + b' ' * i
            self.assertEqual(metal.source_bytes(data, 'fragment'), data + b' ' * (-len(data) % 4))
        for bad in (PS[1:], PS + b'\0', PS + b'\xff', PS + b' ' * package.MAX_STAGE,
                    PS + b'[[texture(0)]]', PS + b'[[ sampler(0)]]', PS + b'[[buffer(1)]]',
                    PS.replace(b'mesh_uniforms_1', b'other'), PS.replace(b'fragment_main', b'other'),
                    PS.replace(b'graph_source_1', b'other'), PS.replace(b'texture(0)', b'texture(1)'),
                    PS.replace(b'access::sample', b'access::write'), PS.replace(b'.read(', b'.sample('),
                    PS.replace(b'int(0)', b'int(1)'), PS.replace(b'position_0.xy', b'position_0.yx'),
                    PS.replace(b'.z)', b'.x)'), PS + b'x.read(xy, 0);', PS + b'x.sample(xy);'):
            with self.subTest(bad=bad[-80:]), self.assertRaises(ValueError):
                metal.source_bytes(bad, 'fragment')
        for bad in (VS + b'[[texture(0)]]', VS + b'graph_source_1.read(xy, 0);'):
            with self.assertRaises(ValueError):
                metal.source_bytes(bad, 'vertex')

    def test_helper_must_use_the_sampled_argument(self):
        # Slang may keep the read, its reflection and the call even if the
        # second float4 never appears in the generated helper body.
        helper = (b'float4 mesh_fragment_7(float4 _S1, float4 _S2, Context thread* ctx) {\n'
                  b'    return _S2.zyxw * _S1;\n}\n')
        caller = PS.replace(b'[[fragment]]', helper + b'[[fragment]]').replace(
            b'return (graph', b'return mesh_fragment_7(input.color, ((graph').replace(
            b'.z));', b'.z))), &context);')
        self.assertTrue(metal.source_bytes(caller, 'fragment').startswith(caller))
        nested = caller.replace(b'return _S2.zyxw', b'if (_S1.x > 0) { return _S1; } return _S2')
        self.assertTrue(metal.source_bytes(nested, 'fragment').startswith(nested))
        for bad in (caller.replace(b'mesh_fragment_7(input', b'mesh_fragment_8(input'),
                    caller.replace(b'input.color, ((', b'input.color, _S1, ((')):
            with self.assertRaises(ValueError):
                metal.source_bytes(bad, 'fragment')
        self.mock_tools()
        graph.build(self.source, self.output, target='metal')
        good = self.output.read_bytes(), self.meta.read_bytes()
        for expr in (b'_S1', b'_S21', b'_S1 /* _S2 */', b'_S1 // _S2\n'):
            bad = caller.replace(b'_S2.zyxw * _S1', expr).replace(
                b'[[fragment]]', b'float4 other(float4 _S2) { return _S2; }\n[[fragment]]')
            with self.subTest(expr=expr), patch(__name__ + '.PS', bad), self.assertRaisesRegex(ValueError, 'unused'):
                graph.build(self.source, self.output, target='metal')
            self.assertEqual((self.output.read_bytes(), self.meta.read_bytes()), good)

    def test_reflection_and_last_good(self):
        for stage in ('vertex', 'fragment'):
            info = reflection(stage)
            info['parameters'].append(dict(name='extra'))
            with self.assertRaisesRegex(ValueError, 'resource bindings'):
                metal.validate_reflection(info, stage)
        for edit in [lambda p: p['type'].update(baseShape='texture3D'),
                     lambda p: p['type'].update(access='readWrite'),
                     lambda p: p['type']['resultType'].update(elementCount=3),
                     lambda p: p['bindings'][0].update(index=1)]:
            info = reflection('fragment')
            edit(info['parameters'][1])
            with self.assertRaisesRegex(ValueError, 'slot 0'):
                metal.validate_reflection(info, 'fragment')
        info = reflection('fragment')
        info['entryPoints'][0]['bindings'][0]['bindings'][0]['used'] = 0
        with self.assertRaisesRegex(ValueError, 'source read'):
            metal.validate_reflection(info, 'fragment')
        info = reflection('vertex')
        info['entryPoints'][0]['bindings'].append(dict(name='graph_source'))
        with self.assertRaisesRegex(ValueError, 'vertex texture'):
            metal.validate_reflection(info, 'vertex')
        self.mock_tools()
        graph.build(self.source, self.output, target='metal')
        good = self.output.read_bytes(), self.meta.read_bytes()
        with patch(__name__ + '.PS', PS + b'[[sampler(0)]]'), self.assertRaises(ValueError):
            graph.build(ROOT / 'tests/render_graph/swap.slang', self.output, target='metal')
        self.assertEqual((self.output.read_bytes(), self.meta.read_bytes()), good)

    def test_reject_invalid_requests_before_compilation(self):
        with patch.object(package.shared, 'tool', side_effect=AssertionError), patch('sys.stderr'):
            for args in [('--target', 'auto'), ('--tar', 'metal')]:
                with self.assertRaises(SystemExit):
                    graph.main([str(self.source), '-o', str(self.output), *args])
            with self.assertRaises(ValueError):
                graph.build(self.source, self.output, target='auto')
            source = self.root / 'main.slang'
            source.write_bytes(b'#include "part.slang"\n')
            for name in ('graph_source', 'mesh_uniforms', 'mesh_vertices', 'mesh_layout', 'CGPUI_MESH_VERTEX'):
                (self.root / 'part.slang').write_text(name)
                with self.assertRaisesRegex(ValueError, 'reserved'):
                    graph.build(source, self.output, target='metal')
            for group, stages in [(64, package.STAGES), (None, ('compute', *package.STAGES))]:
                with self.assertRaises(ValueError):
                    package.build_snapshot('a.slang', {}, self.output, wrapper=metal.WRAPPER,
                                           include='user_graph_mesh.slang', magic=b'CGGM', parameter_bytes=64,
                                           compile_stage=graph.compile_stage, targets={'metal': metal.FLAGS},
                                           stages=stages, group_size=group, single_target=3)

    @unittest.skipUnless(os.environ.get('CGPUI_TEST_EFFECT_TOOLS') == '1', 'requires Slang SDK')
    def test_real_single_backend_compilers(self):
        for target, backend in enumerate(('dx12', 'vulkan', 'metal'), 1):
            graph.build(self.source, self.output, target=backend)
            self.check_package(target)
        source = self.root / 'ignored.slang'
        source.write_bytes(self.source.read_bytes().replace(b'source * color', b'color'))
        good = self.output.read_bytes(), self.meta.read_bytes()
        with self.assertRaises(ValueError):
            graph.build(source, self.output, target='metal')
        self.assertEqual((self.output.read_bytes(), self.meta.read_bytes()), good)


if __name__ == '__main__':
    unittest.main()
