"""S4 single-target envelopes, reflected dispatch width, Metal bindings and late failures."""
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
import compute_metal as metal
import pack_compute as compute
import shader_package as package

HEADER = b'#include <metal_stdlib>\n'
CS = (HEADER + b'[[kernel]] void compute_main(uint3 id [[thread_position_in_grid]], '
      b'U compute_uniforms_1 [[buffer(2)]], V input_values_1 [[buffer(0)]], S sums_1 [[buffer(1)]]) '
      b'{ atomic_fetch_add_explicit(x,y,z); }')
VS = HEADER + b'[[vertex]] float4 vertex_main(uint id [[vertex_id]]) {}'
PS = HEADER + b'[[fragment]] float4 fragment_main(U compute_uniforms_1 [[buffer(1)]], V results_1 [[buffer(0)]]) {}'
MSL = dict(compute=CS, vertex=VS, fragment=PS)


def reflection(stage, group=64):
    entry = dict(name=stage + '_main', stage=stage)
    if stage == 'compute':
        entry['threadGroupSize'] = [group, 1, 1]
    scalar = dict(kind='scalar', scalarType='uint32')
    fields = []
    for i, name in enumerate(['input_count', 'output_count', 'width', 'height', 'user']):
        shape = scalar if i < 4 else dict(kind='vector', elementCount=4, elementType=scalar)
        fields.append(dict(name=name, type=shape,
                           binding=dict(kind='uniform', offset=4 * i, size=4 if i < 4 else 16)))
    uniform = dict(name='compute_uniforms', type=dict(kind='constantBuffer', elementType=dict(fields=fields)))
    buffer = dict(kind='resource', baseShape='structuredBuffer', resultType=scalar)
    params = dict(compute=[dict(name='input_values', type=buffer),
                           dict(name='sums', type=dict(buffer, access='readWrite')), uniform],
                  vertex=[], fragment=[dict(name='results', type=buffer), uniform])
    for i, param in enumerate(params[stage]):
        param['bindings'] = [dict(kind='constantBuffer', index=i), dict(kind='descriptorTableSlot', index=i)]
    return dict(entryPoints=[entry], parameters=params[stage])


class ComputeTargetTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.source = ROOT / 'tests/compute/count.slang'
        self.output = self.root / 'demo.cgcompute'
        self.meta = self.root / 'demo.cgcompute.json'

    def check_package(self, target, group):
        data = self.output.read_bytes()
        meta = json.loads(self.meta.read_bytes())
        key = ('dxil', 'spirv', 'metal')[target - 1]
        self.assertEqual(unpack_from('<4sIII', data), (b'CGCP', 2, group, target))
        self.assertEqual((meta['abi'], meta['target_id'], meta['group_size'], meta['parameter_bytes']),
                         (2, target, group, 32))
        flags = (metal.flags(group) if key == 'metal' else
                 [*package.TARGETS[key], f'-DCGPUI_GROUP_SIZE={group}'])
        self.assertEqual(meta['flags'], {key: flags})
        wrapper = metal.WRAPPER if key == 'metal' else compute.WRAPPER
        self.assertEqual(meta['wrapper_sha256'], sha256(wrapper.read_bytes()).hexdigest())
        self.assertEqual(meta['source_sha256'], sha256(self.source.read_bytes()).hexdigest())
        self.assertEqual(meta['package_sha256'], sha256(data).hexdigest())
        offset = 16
        self.assertEqual(len(meta['stages']), 3)
        for i, name in enumerate(('compute', 'vertex', 'fragment')):
            tag, size, checksum = unpack_from('<III', data, offset)
            self.assertEqual(tag, 3 * (target - 1) + i + 1)
            self.assertEqual(size % 4, 0)
            offset += 12
            stage = data[offset:offset + size]
            self.assertEqual(len(stage), size)
            self.assertEqual(package.checksum(stage), checksum)
            entry = name + '_main'
            if key == 'metal':
                if name == 'compute':
                    entry += f'_{group}'
                    self.assertIn(f'[[kernel]] void {entry}('.encode(), stage)
                    self.assertNotIn(b' compute_main(', stage)
                else:
                    self.assertIn(f' {entry}('.encode(), stage)
            self.assertEqual(meta['stages'][i], dict(tag=tag, size=size, entry=entry, target=key,
                                                     sha256=sha256(stage).hexdigest()))
            offset += size
        self.assertEqual(len(data), offset)

    def write_msl(self, compiler, wrapper, entry, stage, flags, output):
        self.assertEqual(Path(wrapper).read_bytes(), metal.WRAPPER.read_bytes())
        self.assertEqual(entry, stage + '_main')
        index = ('compute', 'vertex', 'fragment').index(stage)
        self.assertEqual(flags[:-2], [*package.shared.METAL_FLAGS, f'-DCGPUI_COMPUTE_STAGE={index}',
                                      f'-DCGPUI_GROUP_SIZE={self.group}'])
        self.assertEqual(flags[-2], '-reflection-json')
        Path(flags[-1]).write_text(json.dumps(reflection(stage, self.group)))
        output.write_bytes(MSL[stage])

    def mock_tools(self):
        self.enterContext(patch.object(package.shared, 'tool', return_value='slangc'))
        self.enterContext(patch.object(package.shared, 'slangc_version', return_value='fixture'))
        return self.enterContext(patch.object(package.shared, 'compile_one', side_effect=self.write_msl))

    def test_compile_only_the_requested_backend(self):
        compile_one = self.mock_tools()
        with (patch.object(package, 'compile_stage', return_value=bytes(32)) as binary,
              patch.object(compute.contract, 'check_dxil') as dxil, patch('builtins.print')):
            for self.group in (32, 64, 128):
                for target, backend in enumerate(('dx12', 'vulkan', 'metal'), 1):
                    compute.main([str(self.source), '-o', str(self.output), '--target', backend,
                                  '--group-size', str(self.group)])
                    self.check_package(target, self.group)
            expected = (['dxil'] * 3 + ['spirv'] * 3) * 3
            self.assertEqual([c.args[2] for c in binary.call_args_list], expected)
            for call in binary.call_args_list:
                self.assertIs(call.kwargs['check_spirv'].func, compute.contract.check_spirv)
                self.assertIs(call.args[5].func, compute.contract.validate_reflection)
                self.assertEqual(list(call.kwargs['targets']), [call.args[2]])
            self.assertEqual(dxil.call_count, 9)
            self.assertEqual(compile_one.call_count, 9)

    def test_msl_group_symbol_and_bindings(self):
        multiline = CS.replace(b' void compute_main(', b'\nvoid\ncompute_main (')
        for group in (32, 64, 128):
            expected = CS.replace(b'compute_main(', f'compute_main_{group}('.encode())
            for source in (CS, multiline):
                data = metal.source_bytes(source, 'compute', group)
                self.assertEqual(data, expected + b' ' * (-len(expected) % 4))
        for name, source in MSL.items():
            for bad in (source[1:], source + b'\0', source + b'\xff', source.replace(b'_main', b'_other'),
                        source + b'[[sampler(0)]]', source + b'[[texture(0)]]', source + b'[[buffer(1)]]',
                        source + b'[[fragment]]', source + b' ' * package.MAX_STAGE):
                with self.assertRaises(ValueError):
                    metal.source_bytes(bad, name, 64)
        for bad in (CS.replace(b'atomic_fetch_add_explicit', b'atomic_load_explicit'),
                    CS.replace(b'thread_position_in_grid', b'thread_position_in_threadgroup'),
                    CS.replace(b'buffer(1)', b'buffer(0)'), CS + b'void compute_main_32(){}',
                    CS + b'void compute_main(){}', CS.ljust(package.MAX_STAGE)):
            with self.assertRaises(ValueError):
                metal.source_bytes(bad, 'compute', 64)

    def test_parameter_order_is_not_the_binding_contract(self):
        ordered = CS.replace(b'U compute_uniforms_1 [[buffer(2)]], ', b'').replace(
            b') {', b', U compute_uniforms_1 [[buffer(2)]]) {')
        for source in (CS, ordered):
            self.assertIn(b'compute_main_64(', metal.source_bytes(source, 'compute', 64))
        for bad in (CS.replace(b'input_values_1', b'sums_2').replace(b'sums_1', b'input_values_2'),
                    CS.replace(b'sums_1', b'other_1'), CS + b'S sums_2 [[buffer(1)]]'):
            with self.assertRaisesRegex(ValueError, 'bindings'):
                metal.source_bytes(bad, 'compute', 64)
        for slot in (0, 1):
            info = reflection('compute')
            info['parameters'][1]['bindings'][slot]['index'] = 0
            with self.assertRaisesRegex(ValueError, 'binding'):
                metal.validate_reflection(info, 'compute', 64)

    def test_reflection_and_last_good(self):
        self.mock_tools()
        self.group = 64
        compute.build(self.source, self.output, target='metal')
        good = self.output.read_bytes(), self.meta.read_bytes()
        for stage in MSL:
            info = reflection(stage)
            info['parameters'].append(dict(name='extra'))
            with self.assertRaisesRegex(ValueError, 'resource bindings'):
                metal.validate_reflection(info, stage, 64)
        with self.assertRaisesRegex(ValueError, 'thread group size'):
            metal.validate_reflection(reflection('compute', 32), 'compute', 64)
        info = reflection('compute')
        info['parameters'][1]['type'].pop('access')
        with self.assertRaisesRegex(ValueError, 'buffer type'):
            metal.validate_reflection(info, 'compute', 64)
        info = reflection('fragment')
        info['parameters'][1]['type']['elementType']['fields'][-1]['binding']['offset'] = 12
        with self.assertRaisesRegex(ValueError, 'uniform layout'):
            metal.validate_reflection(info, 'fragment', 64)
        self.group = 32
        with patch.dict(MSL, fragment=PS + b'[[texture(0)]]'), self.assertRaises(ValueError):
            compute.build(self.source, self.output, self.group, target='metal')
        self.assertEqual((self.output.read_bytes(), self.meta.read_bytes()), good)

    def test_reject_invalid_requests_before_compilation(self):
        with patch.object(package.shared, 'tool', side_effect=AssertionError), patch('sys.stderr'):
            for args in [('--target', 'auto'), ('--tar', 'metal'), ('--group-size', '48')]:
                with self.assertRaises(SystemExit):
                    compute.main([str(self.source), '-o', str(self.output), *args])
            with self.assertRaises(ValueError):
                compute.build(self.source, self.output, target='auto')
            source = self.root / 'main.slang'
            source.write_bytes(b'#include "part.slang"\n')
            for token in (b'compute_uniforms', b'CGPUI_COMPUTE_STAGE', b'CGPUI_GROUP_SIZE', b'compute_main_64'):
                (self.root / 'part.slang').write_bytes(token)
                with self.assertRaisesRegex(ValueError, 'reserved S4 Metal'):
                    compute.build(source, self.output, target='metal')
            for group, stages in [(None, metal.STAGES), (48, metal.STAGES), (64, package.STAGES)]:
                with self.assertRaises(ValueError):
                    package.build_snapshot('a.slang', {}, self.output, wrapper=metal.WRAPPER,
                                           include='user_compute.slang', magic=b'CGCP', parameter_bytes=32,
                                           compile_stage=compute.compile_stage, targets={'metal': {}},
                                           stages=stages, group_size=group, single_target=3)

    @unittest.skipUnless(os.environ.get('CGPUI_TEST_EFFECT_TOOLS') == '1', 'requires Slang SDK')
    def test_real_single_backend_compilers(self):
        for target, backend in enumerate(('dx12', 'vulkan', 'metal'), 1):
            for group, source in [(32, 'weighted'), (64, 'count'), (128, 'bars')]:
                self.source = ROOT / 'tests/compute' / f'{source}.slang'
                compute.build(self.source, self.output, group, target=backend)
                self.check_package(target, group)


if __name__ == '__main__':
    unittest.main()
