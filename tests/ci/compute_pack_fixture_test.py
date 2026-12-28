"""S4 offline package checks. CGPUI_TEST_EFFECT_TOOLS=1 enables real Slang compilation."""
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
import compute_contract as contract
import pack_compute as compute
import shader_package as package

TOOLS = os.environ.get('CGPUI_TEST_EFFECT_TOOLS') == '1'


class ComputePack(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.folder = Path(directory.name)
        self.source = self.folder / 'count.slang'
        self.output = self.source.with_suffix('.cgcompute')
        self.meta = self.output.with_suffix('.cgcompute.json')
        self.count = (ROOT / 'tests/compute/count.slang').read_bytes()
        self.source.write_bytes(self.count)

    def test_envelope(self):
        stages = [bytes([i]) * (32 + i*4) for i in range(1, 7)]
        with (patch.object(package.shared, 'tool', return_value='slangc'),
              patch.object(package.shared, 'slangc_version', return_value='fixture'),
              patch.object(compute, 'compile_stage', side_effect=stages)):
            compute.build(self.source, self.output)
        meta = json.loads(self.meta.read_bytes())
        data = self.output.read_bytes()
        self.assertEqual(data[:12], pack('<4sII', b'CGCP', 1, 64))
        self.assertEqual((meta['parameter_bytes'], meta['group_size']), (32, 64))
        self.assertEqual(meta['package_sha256'], sha256(data).hexdigest())
        self.assertEqual(meta['wrapper_sha256'], sha256(compute.WRAPPER.read_bytes()).hexdigest())
        self.assertEqual(meta['dependencies']['count.slang'], sha256(self.count).hexdigest())
        self.assertEqual([(s['target'], s['entry']) for s in meta['stages']],
                         [(t, e + '_main') for t in ('dxil', 'spirv') for e in ('compute', 'vertex', 'fragment')])
        offset = 12
        for tag, stage in enumerate(stages, 1):
            self.assertEqual(unpack_from('<III', data, offset), (tag, len(stage), package.checksum(stage)))
            self.assertEqual(data[offset+12:offset+12+len(stage)], stage)
            self.assertEqual(meta['stages'][tag-1]['sha256'], sha256(stage).hexdigest())
            offset += 12 + len(stage)
        self.assertEqual(offset, len(data))

    def test_reject_unbounded_sources(self):
        for size in (0, -32, 31, 48, 65, 256, 64.0):
            with self.assertRaisesRegex(ValueError, 'group size'):
                compute.build(self.source, self.output, size)
        with self.assertRaises(ValueError):
            compute.build(self.source, self.output.with_suffix('.cgmesh'))
        self.source.write_bytes(b'#include "../outside.slang"\n')
        with self.assertRaises(ValueError):
            compute.build(self.source, self.output)
        self.source.write_bytes(b'#include "nested.slang"\n')
        for name in ('input_values', 'results', 'sums'):
            (self.folder / 'nested.slang').write_text(f'uint f(){{return {name}[17];}}', encoding='utf-8')
            with self.assertRaisesRegex(ValueError, 'reserved S4 storage'):
                compute.build(self.source, self.output)

    def test_final_dxil_thread_size_and_bindings(self):
        def shader(group=64, stage=5, slot=0, stride=16):
            table = pack('<I24xB11xIIIII', 48, stage, group, 1, 1, 3, stride)
            for kind in (2, 5, 8):
                table += pack('<4I', kind, 0, slot, slot)
            return bytes(28) + pack('<II4sI', 1, 36, b'PSV0', len(table)) + table

        contract.check_dxil('compute', shader(), 64)
        for bad in (shader(group=32), shader(stage=0), shader(slot=1), shader(stride=128), shader()[:-4]):
            with self.assertRaises(ValueError):
                contract.check_dxil('compute', bad, 64)

    def test_final_spirv_thread_size_and_bindings(self):
        def shader(group=64, stage=5, slot=0, space=0):
            return ([0]*5 + [0x20011, 1, 0x5000f, stage, 1, 0x6e69616d, 0,
                             0x60010, 1, 17, group, 1, 1, 0x4003b, 7, 8, 9,
                             0x40047, 2, 33, slot, 0x40047, 2, 34, space, 0x30047, 2, 24,
                             0x40047, 3, 33, 1, 0x40047, 3, 34, 0])

        contract.check_spirv('compute', shader(), 64)
        for bad in (shader(group=32), shader(stage=4), shader(slot=1), shader(space=1),
                    shader() + [0x30047, 3, 24], shader() + [0x20011, 10]):
            with self.assertRaises(ValueError):
                contract.check_spirv('compute', bad, 64)

    @unittest.skipUnless(TOOLS, 'requires Slang SDK')
    def test_real_groups_and_last_good(self):
        for size, name in [(32, 'weighted'), (64, 'count'), (128, 'bars')]:
            self.source.write_bytes((ROOT / 'tests/compute' / (name + '.slang')).read_bytes())
            compute.build(self.source, self.output, size)
            meta = json.loads(self.meta.read_bytes())
            self.assertEqual(meta['group_size'], size)
            for flags in meta['flags'].values():
                self.assertIn(f'-DCGPUI_GROUP_SIZE={size}', flags)
            self.assertEqual(unpack_from('<I', self.output.read_bytes(), 8)[0], size)
            self.assertEqual(len(meta['stages']), 6)

        good = self.output.read_bytes(), self.meta.read_bytes()
        self.source.write_bytes(b'StructuredBuffer<uint> extra;\n' + self.count.replace(
            b'value + p.user.x', b'value + extra[index]'))
        with self.assertRaisesRegex(ValueError, 'resource bindings'):
            compute.build(self.source, self.output)
        self.source.write_bytes(self.count.replace(b'compute_item', b'no_compute'))
        with self.assertRaises(SystemExit):
            compute.build(self.source, self.output)
        self.assertEqual((self.output.read_bytes(), self.meta.read_bytes()), good)

    @unittest.skipUnless(TOOLS, 'requires Slang SDK')
    def test_real_stage_access_and_capability_rejection(self):
        (self.folder / 'compute.slang').write_bytes(compute.WRAPPER.read_bytes())
        compiler = package.shared.tool('SLANGC', 'slangc')
        targets = {k: [*v, '-DCGPUI_GROUP_SIZE=64'] for k, v in package.TARGETS.items()}
        for target in targets:
            for expr, reason in [(b'value + results[index]', 'buffer usage'),
                                 (b'WaveActiveSum(value)', 'SFI0|OpCapability')]:
                (self.folder / 'user_compute.slang').write_bytes(self.count.replace(b'value + p.user.x', expr))
                with self.subTest(expr=expr, target=target), self.assertRaisesRegex(ValueError, reason):
                    compute.compile_stage(self.folder, compiler, target, 'compute', group_size=64, targets=targets)
            (self.folder / 'user_compute.slang').write_bytes(self.count)
            with self.assertRaisesRegex(ValueError, 'thread group size'):
                compute.compile_stage(self.folder, compiler, target, 'compute', group_size=32, targets=targets)


if __name__ == '__main__':
    unittest.main()
