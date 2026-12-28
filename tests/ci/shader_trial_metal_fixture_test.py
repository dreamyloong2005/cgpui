"""B3 trial using synthetic direct v2 packages and real Metal packer options."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from shader_stage_trial_fixture_test import digest, measure, receipt
from resource_shader_fixture_test import CS, GRAPH_PS, PS, VS, metal, metal_compute, metal_graph, package
from compute_metal import flags as compute_flags
from mesh_metal import FLAGS


def padded(data):
    return data + b' ' * (-len(data) % 4)


def program(path, *, group=64, compiler='fixture', wrapper=b'wrapper', variant=b''):
    compute = path.suffix == '.cgcompute'
    fragment = (GRAPH_PS if path.suffix == '.cggraph' else PS) + variant
    stages = [('vertex_main', VS), ('fragment_main', fragment)]
    if compute:
        kernel = CS.replace(b'64', str(group).encode())
        stages.insert(0, (f'compute_main_{group}', kernel))
        data = metal_compute(kernel, VS, fragment, group)
    elif path.suffix == '.cggraph':
        data = metal_graph(fragment=fragment)
    else:
        data = b'CGMP' + metal(fragment=fragment)[4:]
    meta = dict(abi=2, target_id=3, compiler=compiler, wrapper_sha256=digest(wrapper),
                flags={'metal': compute_flags(group) if compute else FLAGS},
                parameter_bytes=32 if compute else 64, package_sha256=digest(data), stages=[])
    if compute:
        meta['group_size'] = group
    for tag, (entry, payload) in enumerate(stages, 7 if compute else 5):
        payload = padded(payload)
        meta['stages'].append(dict(tag=tag, entry=entry, target='metal', size=len(payload), sha256=digest(payload)))
    path.write_bytes(data)
    receipt(path).write_text(json.dumps(meta), encoding='utf-8')
    return path


class MetalStageTrial(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))

    def test_direct_seven_packages(self):
        paths = [program(self.root / f'{group}.cgcompute', group=group) for group in (32, 64, 128)]
        paths += [program(self.root / 'a.cgmesh'), program(self.root / 'b.cgmesh', wrapper=b'other'),
                  program(self.root / 'a.cggraph'), program(self.root / 'b.cggraph', variant=b'// swap')]
        before = {p: p.read_bytes() for p in self.root.iterdir()}
        result = measure(paths, target='metal')
        self.assertEqual(result, measure(paths[::-1], target='metal'))
        self.assertEqual(result['target'], 'metal')
        self.assertEqual(result['raw_bytes'], sum(len(before[p]) for p in paths))
        self.assertEqual(result['duplicate_bytes'], 6 * len(padded(VS)) + 4 * len(padded(PS)))
        self.assertEqual(result['reusable_bytes'], len(padded(VS)))
        self.assertEqual(result['reused_stages'], [dict(owner='a.cggraph', user='b.cggraph', slot='msl_vs',
                                                        bytes=len(padded(VS)), sha256=digest(padded(VS)))])
        self.assertEqual(before, {p: p.read_bytes() for p in self.root.iterdir()})

    def test_contract_boundaries(self):
        first = program(self.root / 'a.cgcompute')
        second = program(self.root / 'b.cgcompute')
        shared = measure([first, second], target='metal')['reused_stages']
        self.assertEqual([s['slot'] for s in shared], ['msl_cs', 'msl_vs', 'msl_ps'])
        for other in (program(self.root / 'c.cgcompute', group=32), program(self.root / 'd.cgmesh'),
                      program(self.root / 'e.cgcompute', compiler='other'),
                      program(self.root / 'f.cgcompute', wrapper=b'other')):
            with self.subTest(name=other.name):
                result = measure([first, other], target='metal')
                self.assertGreater(result['excluded_bytes'], 0)
                self.assertEqual(result['reusable_bytes'], 0)

    def test_receipt_drift(self):
        for name in ('a.cgcompute', 'b.cgmesh', 'c.cggraph'):
            path = program(self.root / name)
            sidecar = receipt(path)
            good = sidecar.read_bytes()
            for edit in [lambda d: d.update(abi=1), lambda d: d.update(target_id=2),
                         lambda d: d.update(target_id=3.0), lambda d: d.pop('target_id'),
                         lambda d: d.update(group_size=32), lambda d: d.update(parameter_bytes=16),
                         lambda d: d.update(package_sha256='0' * 64), lambda d: d['flags']['metal'].pop('vertex'),
                         lambda d: d['flags']['metal']['fragment'].pop(),
                         lambda d: d['flags']['metal'].update(vertex=d['flags']['metal']['fragment']),
                         lambda d: d['stages'][0].update(entry='compute_main'),
                         lambda d: d['stages'][0].update(tag=1), lambda d: d['stages'][0].update(target='dxil'),
                         lambda d: d['stages'][0].update(sha256='f' * 64)]:
                meta = json.loads(good)
                edit(meta)
                sidecar.write_text(json.dumps(meta))
                with self.subTest(name=name, meta=meta), self.assertRaises(ValueError):
                    measure([path], target='metal')

    def test_direct_only(self):
        path = program(self.root / 'mesh.cgmesh')
        for options in [dict(target='dual'), dict(target='metal', trimmed=self.root)]:
            with self.assertRaises(ValueError):
                measure([path], **options)
        for target in (None, 1, 2):
            data = package(b'CGMP', target)
            path.write_bytes(data)
            meta = json.loads(receipt(path).read_bytes())
            meta['package_sha256'] = digest(data)
            receipt(path).write_text(json.dumps(meta))
            with self.subTest(target=target), self.assertRaises(ValueError):
                measure([path], target='metal')
        effect = self.root / 'effect.cgeffect'
        effect.write_bytes(metal())
        with self.assertRaisesRegex(ValueError, 'unsupported package'):
            measure([effect], target='metal')


if __name__ == '__main__':
    unittest.main()
