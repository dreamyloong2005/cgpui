"""Single-target S1 transport, checked without running a graphics device."""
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
import effect_metal as metal
import pack_effect as pack

HEADER = b'#include <metal_stdlib>\n'
VS = HEADER + b'[[vertex]] V vertex_main(V effect_vertices_1 [[buffer(0)]], Size effect_viewport_1 [[buffer(1)]]) {}'
PS = HEADER + b'[[fragment]] float4 fragment_main(C effect_uniforms_1 [[buffer(0)]]) {}\n'


def reflection(stage):
    params = [dict(name='effect_vertices'), dict(name='effect_viewport')]
    if stage == 'fragment':
        fields = [dict(name=k, binding=dict(offset=o, size=s))
                  for k, o, s in [('info', 0, 16), ('coverage', 16, 16), ('params', 32, 128)]]
        params = [dict(name='effect_uniforms', type=dict(elementType=dict(fields=fields)))]
    for i, param in enumerate(params):
        param['bindings'] = [dict(kind='constantBuffer', index=i), dict(kind='descriptorTableSlot', index=i)]
    return dict(entryPoints=[dict(name=stage + '_main', stage=stage)], parameters=params)


class EffectTargetTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.source = ROOT / 'examples/component_lab/effects/progress.slang'
        self.output = self.root / 'demo.cgeffect'
        self.meta = self.root / 'demo.cgeffect.json'

    def check_package(self, backend, target):
        data = self.output.read_bytes()
        meta = json.loads(self.meta.read_bytes())
        key = ['dxil', 'spirv', 'metal'][target - 1]
        self.assertEqual(unpack_from('<4sII', data), (b'CGEF', 2, target))
        self.assertEqual((meta['abi'], meta['target_id'], meta['parameter_bytes']), (2, target, 128))
        self.assertEqual(list(meta['flags']), [key])
        self.assertEqual(meta['package_sha256'], sha256(data).hexdigest())
        wrapper = metal.WRAPPER if backend == 'metal' else pack.WRAPPER
        self.assertEqual(meta['wrapper_sha256'], sha256(wrapper.read_bytes()).hexdigest())
        offset = 12
        self.assertEqual(len(meta['stages']), 2)
        for row, name in zip(meta['stages'], ('vertex', 'fragment')):
            tag, size, checksum = unpack_from('<III', data, offset)
            self.assertEqual(tag, 2 * target - int(name == 'vertex'))
            self.assertEqual(size % 4, 0)
            offset += 12
            stage = data[offset:offset + size]
            self.assertEqual(len(stage), size)
            self.assertEqual(pack.checksum(stage), checksum)
            self.assertEqual(row, dict(tag=tag, size=size, entry=name + '_main', target=key,
                                       sha256=sha256(stage).hexdigest()))
            if backend == 'metal':
                self.assertEqual(stage, metal.source_bytes(stage, name))
            offset += size
        self.assertEqual(len(data), offset)

    def test_compile_only_the_requested_backend(self):
        with (patch.object(pack.shared, 'tool', return_value='slangc'),
              patch.object(pack.shared, 'slangc_version', return_value='fixture'),
              patch.object(pack.shared, 'compile_one', side_effect=self.write_msl) as compile_one,
              patch.object(pack.package, 'compile_stage', return_value=bytes(32)) as binary,
              patch.object(pack.shader_capabilities, 'check_dxil') as dxil):
            for target, backend in enumerate(('dx12', 'vulkan', 'metal'), 1):
                pack.build(self.source, self.output, target=backend)
                self.check_package(backend, target)
            self.assertEqual([c.args[2] for c in binary.call_args_list], ['dxil'] * 2 + ['spirv'] * 2)
            self.assertEqual(dxil.call_count, 2)
            self.assertEqual(compile_one.call_count, 2)
            with self.assertRaises(ValueError):
                pack.build(self.source, self.output, target='auto')

    def write_msl(self, compiler, wrapper, entry, stage, flags, output):
        self.assertEqual(Path(wrapper).read_bytes(), metal.WRAPPER.read_bytes())
        self.assertEqual(flags[:-2], metal.FLAGS[stage])
        self.assertEqual(flags[-2], '-reflection-json')
        Path(flags[-1]).write_text(json.dumps(reflection(stage)))
        output.write_bytes(VS if stage == 'vertex' else PS)

    def test_msl_transport_and_extra_bindings(self):
        for stage, source in (('vertex', VS), ('fragment', PS)):
            for i in range(4):
                data = source + b'\n' * i
                self.assertEqual(metal.source_bytes(data, stage), data + b' ' * (-len(data) % 4))
            for bad in (source[1:], source + b'\0', source + b'\xff', source.replace(b'_main', b'_other'),
                        source.replace(b'buffer(0)', b'buffer(1)'), source + b'[[texture(0)]]',
                        source + b' ' * pack.MAX_STAGE, PS if stage == 'vertex' else VS):
                with self.assertRaises(ValueError):
                    metal.source_bytes(bad, stage)
            info = reflection(stage)
            info['parameters'].append(dict(name='image'))
            with self.assertRaisesRegex(ValueError, 'resource bindings'):
                metal.validate_reflection(info, stage)
        info = reflection('fragment')
        info['parameters'][0]['type']['elementType']['fields'][2]['binding']['offset'] = 16
        with self.assertRaisesRegex(ValueError, 'uniform layout'):
            metal.validate_reflection(info, 'fragment')

    def test_reserved_transport_in_include_keeps_last_good(self):
        source = self.root / 'main.slang'
        source.write_bytes(b'#include "part.slang"\n')
        self.output.write_bytes(b'old')
        self.meta.write_bytes(b'meta')
        for token in (b'effect_uniforms', b'effect_vertices', b'effect_viewport', b'CGPUI_EFFECT_VERTEX'):
            (self.root / 'part.slang').write_bytes(token)
            with patch.object(pack.shared, 'tool', side_effect=AssertionError), self.assertRaises(ValueError):
                pack.build(source, self.output, target='metal')
            self.assertEqual((self.output.read_bytes(), self.meta.read_bytes()), (b'old', b'meta'))

    @unittest.skipUnless(os.environ.get('CGPUI_TEST_EFFECT_TOOLS') == '1', 'requires Slang SDK')
    def test_real_single_backend_compilers(self):
        for target, backend in enumerate(('dx12', 'vulkan', 'metal'), 1):
            pack.build(self.source, self.output, target=backend)
            self.check_package(backend, target)


if __name__ == '__main__':
    unittest.main()
