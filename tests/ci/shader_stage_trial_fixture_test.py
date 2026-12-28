"""B3 stage-sharing estimates use verified receipts, not device-executable shaders."""
from hashlib import sha256
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

from trim_shader_package_fixture_test import fixture
from shader_package import TARGETS
from trim_shader_package import trim

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
from shader_stage_trial import measure

MAGIC = {'.cgmesh': b'CGMP', '.cggraph': b'CGGM', '.cgcompute': b'CGCP'}


def digest(data):
    return sha256(data).hexdigest()


def receipt(path):
    return path.with_name(path.name + '.json')


def program(path, *, group=64, corrupt=None, compiler='fixture', wrapper=b'wrapper', variant=None):
    magic = MAGIC[path.suffix]
    header, stages, records = fixture(magic, group, corrupt)
    data = header + b''.join(records)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    compute = magic == b'CGCP'
    entries = ['compute_main', 'vertex_main', 'fragment_main'] if compute else ['vertex_main', 'fragment_main']
    flags = {key: list(values) for key, values in TARGETS.items()}
    if variant:
        flags[variant].append('-DVARIANT=1')
    src = path.stem + '.slang'
    source_hash = digest(src.encode())
    info = dict(abi=1, compiler=compiler, parameter_bytes=32 if compute else 64, source=src,
                source_sha256=source_hash, dependencies={src: source_hash}, wrapper_sha256=digest(wrapper),
                flags=flags, stages=[], package_sha256=digest(data))
    if compute:
        info['group_size'] = group
        for options in flags.values():
            options.append(f'-DCGPUI_GROUP_SIZE={group}')
    for i, stage in enumerate(stages):
        target = 'dxil' if i < len(entries) else 'spirv'
        info['stages'].append(dict(tag=i + 1, target=target, entry=entries[i % len(entries)],
                                   size=len(stage), sha256=digest(stage)))
    receipt(path).write_text(json.dumps(info), encoding='utf-8')
    return path


def changed(tag, data):
    return data[:-1] + b'!' if tag == 1 else data


class ShaderStageTrial(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))

    def check_report(self, paths, duplicates, reusable, target='dual', trimmed=None):
        result = measure(paths, target=target, trimmed=trimmed)
        self.assertEqual(result, measure(paths[::-1], target=target, trimmed=trimmed))
        self.assertEqual((result['duplicate_bytes'], result['reusable_bytes']), (duplicates, reusable))
        self.assertGreater(result['zip_bytes'], 0)
        self.assertGreater(result['trial_zip_bytes'], 0)
        self.assertEqual(result['saved_zip_bytes'], result['zip_bytes'] - result['trial_zip_bytes'])
        expected = []
        for path in paths:
            data = (trimmed / path.name if trimmed else path).read_bytes()
            expected.append((path.name, len(data), digest(data), digest(receipt(path).read_bytes())))
        self.assertEqual(result['raw_bytes'], sum(row[1] for row in expected))
        self.assertCountEqual([(f['name'], f['bytes'], f['sha256'], f['receipt_sha256']) for f in result['files']],
                              expected)

    def test_dual_trial(self):
        paths = [program(self.root / 'z.cgmesh'), program(self.root / 'b.cgmesh'),
                 program(self.root / 'a.cgmesh', corrupt=changed)]
        before = {p: p.read_bytes() for p in self.root.iterdir()}
        _, stages, _ = fixture(b'CGMP')
        repeated = sum(map(len, stages + stages[1:]))
        self.check_report(paths, repeated, repeated)
        self.assertEqual(before, {p: p.read_bytes() for p in self.root.iterdir()})

    def test_contract_boundaries(self):
        first = program(self.root / 'one.cgmesh')
        _, stages, _ = fixture(b'CGMP')
        repeated = sum(map(len, stages))
        for other in [program(self.root / 'two.cgmesh', compiler='another'),
                      program(self.root / 'three.cgmesh', wrapper=b'another'),
                      program(self.root / 'four.cggraph')]:
            with self.subTest(name=other.name):
                self.check_report([first, other], repeated, 0)
        # Options constrain only the target they were passed to.
        variant = program(self.root / 'flags.cgmesh', variant='dxil')
        self.check_report([first, variant], repeated, sum(map(len, stages[2:])))
        # The same DXBC bytes in a vertex and fragment record are not interchangeable.
        alias = program(self.root / 'alias.cgmesh', corrupt=lambda i, s: stages[0] if i == 2 else s)
        self.check_report([alias], len(stages[0]), 0)
        groups = [program(self.root / f'g{n}.cgcompute', group=n) for n in (32, 128)]
        self.check_report(groups, sum(map(len, fixture(b'CGCP')[1])), 0)

    def test_target_selection_and_tamper(self):
        paths = [program(self.root / f'{n}.cgcompute') for n in ('one', 'two')]
        _, stages, _ = fixture(b'CGCP')
        for target, selected in [('dx12', stages[:3]), ('vulkan', stages[3:])]:
            folder = self.root / target
            for path in paths:
                trim(path, folder / path.name, target)
            repeated = sum(map(len, selected))
            self.check_report(paths, repeated, repeated, target, folder)
        output = self.root / 'dx12' / paths[0].name
        other = program(self.root / 'other.cgcompute', corrupt=changed)
        trim(other, self.root / 'dx12' / other.name, 'dx12')
        for bad in [output.read_bytes()[:-1], (self.root / 'vulkan' / output.name).read_bytes(),
                    (self.root / 'dx12' / other.name).read_bytes(), paths[0].read_bytes()]:
            output.write_bytes(bad)
            with self.assertRaises(ValueError):
                measure(paths, target='dx12', trimmed=output.parent)
        # The receipt must cover even the discarded v1 target.
        meta = json.loads(receipt(paths[0]).read_bytes())
        meta['stages'][0]['sha256'] = '0' * 64
        receipt(paths[0]).write_text(json.dumps(meta))
        with self.assertRaises(ValueError):
            measure(paths, target='vulkan', trimmed=self.root / 'vulkan')

    def test_receipt_drift(self):
        path = program(self.root / 'compute.cgcompute')
        sidecar = receipt(path)
        good = sidecar.read_bytes()
        for edit in [lambda d: d.update(package_sha256='0' * 64), lambda d: d.update(abi=2),
                     lambda d: d.update(group_size=32), lambda d: d.update(wrapper_sha256='short'),
                     lambda d: d['flags']['spirv'].pop(), lambda d: d['flags'].pop('dxil'),
                     lambda d: d['stages'].pop(), lambda d: d['stages'][0].update(tag=2),
                     lambda d: d['stages'][0].update(size=64), lambda d: d['stages'][0].update(target='spirv'),
                     lambda d: d['stages'][0].update(entry='fragment_main'),
                     lambda d: d['stages'][0].update(sha256='f' * 64)]:
            meta = json.loads(good)
            edit(meta)
            sidecar.write_text(json.dumps(meta))
            with self.subTest(meta=meta), self.assertRaises(ValueError):
                measure([path])
        for broken in [b'{', b'null', b'\xff', b'{"abi":1,' + good[1:]]:
            sidecar.write_bytes(broken)
            with self.assertRaises(ValueError):
                measure([path])
        sidecar.unlink()
        with self.assertRaises((OSError, ValueError)):
            measure([path])

    def test_input_errors(self):
        first = program(self.root / 'one.cggraph')
        second = program(self.root / 'other' / 'ONE.cggraph')
        for paths in [[], [first, first], [first, second]]:
            with self.assertRaises(ValueError):
                measure(paths)
        for options in [dict(target='metal'), dict(target='vulkan'), dict(trimmed=self.root)]:
            with self.assertRaises(ValueError):
                measure([first], **options)
        with self.assertRaises((ValueError, OSError)):
            measure([first], target='dx12', trimmed=self.root / 'absent')


if __name__ == '__main__':
    unittest.main()
