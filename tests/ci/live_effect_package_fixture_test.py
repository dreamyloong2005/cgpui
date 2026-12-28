"""H2 final-publication audit with the real watcher and packer, no compiler or device."""
from contextlib import redirect_stderr
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
from struct import pack, pack_into
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from live_effect_package import package_evidence
from effect_target_fixture_test import PS, VS
import pack_effect
import watch_effect

SLOTS = dict(dx12=['dx_vs', 'dx_ps'], vulkan=['vk_vs', 'vk_ps'], metal=['msl_vs', 'msl_ps'])
SLOTS['dual'] = SLOTS['dx12'] + SLOTS['vulkan']


def dxil(vertex, slot=0):
    table = bytearray(56)
    pack_into('<I', table, 0, 48)
    table[28] = vertex
    table[52] = vertex
    if vertex:
        table.extend(pack('<6I', 20, 2, 0, slot, slot, 13))
    code = pack('<II4sIII', 0x10060 if vertex else 0x60, 6, b'DXIL', 256, 16, 0)
    chunks = pack('<4sI', b'PSV0', len(table)) + table + pack('<4sI', b'DXIL', len(code)) + code
    return pack('<4s20x4I', b'DXBC', 40 + len(chunks), 2, 40, 48 + len(table)) + chunks


def spirv(vertex, storage=9):
    words = [0x07230203, 0x00010300, 0, 5, 0, 0x20011, 1, 0x5000f, 0 if vertex else 4, 1, 0x6e69616d, 0]
    if vertex:
        words += [0x4003b, 2, 3, storage]
    return pack(f'<{len(words)}I', *words)


def compile_only(folder, compiler, target, stage):
    vertex = stage == 'vertex'
    if target == 'metal':
        return pack_effect.effect_metal.source_bytes(VS if vertex else PS, stage)
    return dxil(vertex) if target == 'dxil' else spirv(vertex)


class LiveEffectPackage(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.source = self.root / 'progress.slang'
        self.source.write_bytes(b'#include "color.slang"\r\n')
        self.include = self.root / 'color.slang'
        self.include.write_bytes(b'#include "nested.slang"\n')
        (self.root / 'nested.slang').write_bytes(b'green')
        self.config = self.root / 'progress.live.json'
        self.live = self.root / 'progress.cglive'
        self.blob = self.root / 'progress.cgeffect'
        self.sidecar = self.root / 'progress.cgeffect.json'
        self.enterContext(patch.object(pack_effect.shared, 'tool', return_value='fixture'))
        self.enterContext(patch.object(pack_effect.shared, 'slangc_version', return_value='2026.1-fixture'))
        self.enterContext(patch.object(pack_effect.shared, 'compile_one', side_effect=AssertionError))
        self.enterContext(patch.object(pack_effect, 'compile_stage', side_effect=compile_only))
        self.compiler = self.enterContext(patch.object(pack_effect, 'compile_target', side_effect=compile_only))

    def poll(self):
        with patch.object(watch_effect.time, 'monotonic', side_effect=[1., 1.2]):
            self.watcher.poll()
            self.watcher.poll()

    def publish(self, target):
        self.watcher = watch_effect.EffectWatch(self.source, self.config, self.root,
                                                target=None if target == 'dual' else target)
        self.poll()
        self.assertTrue(self.watcher.ready)

    def test_watcher_round_trip_and_target_selection(self):
        for target, slots in SLOTS.items():
            self.publish(target)
            before = {p: p.read_bytes() for p in self.root.iterdir()}
            result = package_evidence(self.root, target)
            self.assertEqual(result, json.loads(json.dumps(result)))
            self.assertEqual(result['compiler'], '2026.1-fixture')
            self.assertEqual(result['revision'], 1)
            self.assertEqual(result['version'], 1 if target == 'dual' else 2)
            self.assertEqual(result['target'], target)
            self.assertEqual(result['package_sha256'], sha256(before[self.blob]).hexdigest())
            self.assertEqual(result['receipt_sha256'], sha256(before[self.sidecar]).hexdigest())
            self.assertEqual(result['dependencies'], {p.name: sha256(b).hexdigest() for p, b in before.items()
                                                      if p.suffix == '.slang'})
            meta = json.loads(before[self.sidecar])
            self.assertEqual(result['wrapper_sha256'], meta['wrapper_sha256'])
            self.assertEqual(result['stages'], dict(zip(slots, [s['sha256'] for s in meta['stages']], strict=True)))
            for other in [*SLOTS, 'auto']:
                if target != other:
                    with self.subTest(target=target, other=other), self.assertRaises(ValueError):
                        package_evidence(self.root, other)
            self.assertEqual(before, {p: p.read_bytes() for p in self.root.iterdir()})

    def test_config_reuse_and_error_preserving_last_package(self):
        self.publish('metal')
        first = package_evidence(self.root, 'metal')
        self.config.write_bytes(b'{"scene":"progress","schema":1}')
        with self.assertRaises(ValueError):
            package_evidence(self.root, 'metal')
        self.poll()
        self.assertEqual(self.compiler.call_count, 2)
        self.assertEqual(package_evidence(self.root, 'metal'), dict(first, revision=2))
        self.compiler.side_effect = ValueError('rejected')
        self.include.write_bytes(b'bad')
        with redirect_stderr(StringIO()):
            self.poll()
        self.include.write_bytes(b'#include "nested.slang"\n')
        with self.assertRaises(ValueError):  # Even though source and receipt match again.
            package_evidence(self.root, 'metal')
        self.poll()
        self.assertEqual(package_evidence(self.root, 'metal'), dict(first, revision=4))

    def test_actual_sources_envelope_and_live_bytes(self):
        self.publish('dual')
        for p in [self.source, self.include, self.root / 'nested.slang', self.blob, self.live]:
            good = p.read_bytes()
            for bad in [good + b'!', good[:-1], good[:1], good[:-1] + b'\0']:
                if bad == good:
                    continue
                p.write_bytes(bad)
                with self.subTest(name=p.name), self.assertRaises(ValueError):
                    package_evidence(self.root, 'dual')
            p.write_bytes(good)
        self.source.write_bytes(b'no include')
        self.publish('dual')
        with self.assertRaisesRegex(ValueError, 'color include'):
            package_evidence(self.root, 'dual')

    def test_stale_receipt_and_json_type_drift(self):
        self.publish('dx12')
        good = self.sidecar.read_bytes()
        for edit in (lambda m: m.update(compiler=''), lambda m: m.update(compiler='1.2\nother'),
                     lambda m: m.update(compiler=1), lambda m: m.update(abi=2.0), lambda m: m.update(target_id=True),
                     lambda m: m.update(parameter_bytes=64), lambda m: m.update(package_sha256='0' * 64),
                     lambda m: m.update(wrapper_sha256='0' * 64), lambda m: m.update(source='other.slang'),
                     lambda m: m.update(source_sha256='0' * 64), lambda m: m['dependencies'].pop('color.slang'),
                     lambda m: m['dependencies'].update(other='0' * 64), lambda m: m['flags']['dxil'].pop(),
                     lambda m: m['stages'].pop(), lambda m: m['stages'][0].update(tag=True),
                     lambda m: m['stages'][1].update(target='metal'), lambda m: m['stages'][1].update(size=32),
                     lambda m: m['stages'][0].update(entry='fragment_main'),
                     lambda m: m['stages'][0].update(sha256='0' * 64)):
            altered = json.loads(good)
            edit(altered)
            self.sidecar.write_text(json.dumps(altered))
            with self.subTest(meta=altered), self.assertRaises(ValueError):
                package_evidence(self.root, 'dx12')
        for bad in [b'null', b'{', b'{"abi":1,' + good[1:], good + bytes(65536)]:
            self.sidecar.write_bytes(bad)
            with self.assertRaises(ValueError):
                package_evidence(self.root, 'dx12')

    def test_wrong_stage_and_bindings_even_with_matching_receipt(self):
        for target, wrong in [('dx12', dxil(False)), ('dx12', dxil(True, 1)), ('vulkan', spirv(False)),
                              ('vulkan', spirv(True, 2)), ('metal', VS.replace(b'buffer(0)', b'buffer(1)'))]:
            def malformed(folder, compiler, kind, stage):
                if stage == 'vertex':
                    return wrong + b' ' * (-len(wrong) % 4)
                return compile_only(folder, compiler, kind, stage)

            self.compiler.side_effect = malformed
            self.publish(target)
            with self.subTest(target=target), self.assertRaises(ValueError):
                package_evidence(self.root, target)


if __name__ == '__main__':
    unittest.main()
