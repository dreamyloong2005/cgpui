"""B3 schema-1 shader resources: only local fixture bytes, no GPU or compiler."""
from hashlib import sha256
from pathlib import Path
from struct import pack
from tempfile import TemporaryDirectory
import unittest

from resource_manifest_test import row
from trim_shader_package_fixture_test import fixture
from offscreen_packages import checksum
from resource_tools.manifest import make_manifest


FORMATS = {'.cgeffect': b'CGEF', '.cgmesh': b'CGMP', '.cggraph': b'CGGM', '.cgcompute': b'CGCP'}
HOSTS = (('windows', 'dx12'), ('windows', 'vulkan'), ('linux', 'vulkan'), ('macos', 'metal'))
CS = b'#include <metal_stdlib>\n[[kernel]] void compute_main_64() {}\n'
VS = b'#include <metal_stdlib>\n[[vertex]] Varyings vertex_main() {}\n'
PS = b'#include <metal_stdlib>\n[[fragment]] float4 fragment_main() {}\n// \xe5\x9b\xbe\n'
GRAPH_PS = (b'#include <metal_stdlib>\n[[fragment]] float4 fragment_main(texture2d<float> src [[texture(0)]]) '
            b'{ return src.read(uint2(0)); }\n')


def metal_records(blob, stages):
    for tag, data in stages:
        data += b' ' * (-len(data) % 4)
        blob += pack('<III', tag, len(data), checksum(data)) + data
    return blob


def metal(vertex=VS, fragment=PS):
    return metal_records(pack('<4sII', b'CGEF', 2, 3), ((5, vertex), (6, fragment)))


def metal_compute(kernel=CS, vertex=VS, fragment=PS, group=64):
    return metal_records(pack('<4sIII', b'CGCP', 2, group, 3), ((7, kernel), (8, vertex), (9, fragment)))


def metal_graph(vertex=VS, fragment=GRAPH_PS):
    return metal_records(pack('<4sII', b'CGGM', 2, 3), ((5, vertex), (6, fragment)))


def package(magic, target=None, **changes):
    header, _, records = fixture(magic, **changes)
    if target is not None:
        header = magic + pack('<I', 2) + header[8:] + pack('<I', target)
        half = len(records) // 2
        records = records[(target - 1) * half:target * half]
    return header + b''.join(records)


def pin(blob):
    return dict(size=len(blob), sha256=sha256(blob).hexdigest())


class ShaderResources(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))

    def manifest(self, item, platform='windows', backend='dx12', *, inventory=False):
        return make_manifest(dict(schema=1, resources=[item]), self.root, platform, backend, inventory=inventory)

    def test_actual_backend_even_for_any_and_inventory(self):
        for suffix, magic in FORMATS.items():
            item = row('shader' + suffix)
            cases = [(None, ('dx12', 'vulkan')), (1, ('dx12',)), (2, ('vulkan',)), (3, ('metal',))]
            for target, allowed in cases:
                if target == 3:
                    data = {b'CGCP': metal_compute(), b'CGGM': metal_graph()}.get(magic, magic + metal()[4:])
                else:
                    data = package(magic, target)
                (self.root / item['path']).write_bytes(data)
                for platform, backend in HOSTS:
                    for inventory in (False, True):
                        with self.subTest(magic=magic, target=target, host=(platform, backend), inventory=inventory):
                            if backend not in allowed:
                                with self.assertRaises(ValueError):
                                    self.manifest(item, platform, backend, inventory=inventory)
                                continue
                            result = self.manifest(item, platform, backend, inventory=inventory)
                            self.assertEqual(result['schema'], 1)
                            self.assertEqual(result['resources'], [dict(item, status='present', **pin(data))])
                            self.assertEqual(result['totals']['bundled_bytes'], len(data))

    def test_metal_graphics_only_for_v2_effects_and_meshes(self):
        valid = metal()
        path = self.root / 'cache.CgEfFeCt'
        path.write_bytes(valid)
        item = row('program.bin', source=path.name)
        self.assertEqual(self.manifest(item, 'macos', 'metal')['totals']['present_bytes'], len(valid))
        invalid = [valid[:11], valid[:-1], valid + b'!', valid[:-1] + b'!', valid[:12] + pack('<I', 1) + valid[16:],
                   valid[:8] + pack('<I', 4) + valid[12:], valid[:4] + pack('<I', 1) + valid[12:],
                   package(b'CGEF') + valid[12:], metal(PS, VS), metal(VS[1:]), metal(VS + b'\0'),
                   metal(fragment=PS + b'\xc0\x80'), metal(VS.replace(b'vertex_main', b'other')),
                   metal(fragment=PS.replace(b'[[fragment]]', b'')), metal(VS.replace(b'[[vertex]]', b'') + b'[[vertex]]')]
        for name, magic in (('cache.CgEfFeCt', b'CGEF'), ('cache.CgMeSh', b'CGMP')):
            for i, bad in enumerate(invalid):
                data = magic + bad[4:]
                (self.root / name).write_bytes(data)
                with self.subTest(name=name, case=i), self.assertRaises(ValueError):
                    self.manifest(dict(item, source=name, **pin(data)), 'macos', 'metal', inventory=True)

    def test_metal_graph_requires_one_fragment_texture(self):
        path = self.root / 'cache.CgGrApH'
        item = row('graph.bin', source=path.name)
        valid = metal_graph()
        path.write_bytes(valid)
        self.assertEqual(self.manifest(item, 'macos', 'metal')['totals']['present_bytes'], len(valid))
        invalid = [b'CGMP' + valid[4:], b'CGGM' + metal()[4:], valid[:8] + pack('<I', 4) + valid[12:],
                   valid[:12] + pack('<I', 1) + valid[16:], valid[:-1], valid + b'!', valid[:-1] + b'!',
                   metal_graph(VS + b'[[texture(0)]]'), metal_graph(VS + b'[[sampler(0)]]'), metal_graph(VS + b'\0')]
        invalid.extend(metal_graph(fragment=bad) for bad in (
            GRAPH_PS.replace(b'texture(0)', b'texture(1)'), GRAPH_PS.replace(b'.read(', b'.other('),
            GRAPH_PS + b'[[texture(0)]]', GRAPH_PS + b'[[sampler(0)]]', GRAPH_PS + b'\x80', PS))
        for i, data in enumerate(invalid):
            path.write_bytes(data)
            with self.subTest(case=i), self.assertRaises(ValueError):
                self.manifest(dict(item, **pin(data)), 'macos', 'metal', inventory=True)
        path = self.root / 'mesh.cgmesh'
        for data in (valid, b'CGMP' + valid[4:], b'CGMP' + metal(VS + b'[[texture(0)]]')[4:]):
            path.write_bytes(data)
            with self.assertRaises(ValueError):
                self.manifest(row(path.name, **pin(data)), 'macos', 'metal')

    def test_metal_compute_group_and_stages(self):
        path = self.root / 'cache.CgCoMpUtE'
        item = row('compute.bin', source=path.name)
        for group in (32, 64, 128):
            data = metal_compute(CS.replace(b'64', str(group).encode()), group=group)
            path.write_bytes(data)
            result = self.manifest(item, 'macos', 'metal')
            self.assertEqual(result['resources'][0]['sha256'], pin(data)['sha256'])
        good = metal_compute()
        invalid = [good[:15], good[:-1], good + b'!', good[:-1] + b'!', good[:16] + pack('<I', 5) + good[20:],
                   good[:8] + pack('<II', 3, 64) + good[16:], good[:16] + metal()[12:],
                   good[:4] + pack('<I', 1) + good[8:12] + good[16:], metal_compute(group=48), metal_compute(group=32),
                   metal_compute(CS[1:]), metal_compute(CS + b'\0'), metal_compute(CS + b'\x80'),
                   metal_compute(CS.replace(b'64', b'640')), metal_compute(CS.replace(b'[[kernel]]', b'') + b'[[kernel]]'),
                   metal_compute(CS + b'[[kernel]] void other() {}'),
                   metal_compute(CS.replace(b'64', b'32') + b'void compute_main_64() {}'),
                   metal_compute(VS, CS, PS), metal_compute(CS, PS, VS), metal_compute(fragment=PS + b'\0')]
        for i, data in enumerate(invalid):
            path.write_bytes(data)
            with self.subTest(case=i), self.assertRaises(ValueError):
                self.manifest(dict(item, **pin(data)), 'macos', 'metal', inventory=True)

    def test_effect_outer_containers_checked_before_target_selection(self):
        path = self.root / 'program.cgeffect'
        for target, tag, backend in ((None, 1, 'vulkan'), (None, 4, 'dx12'), (1, 2, 'dx12'), (2, 3, 'vulkan')):
            data = package(b'CGEF', target, corrupt=lambda n, s: b'BAD!' + s[4:] if n == tag else s)
            path.write_bytes(data)
            with self.subTest(target=target, tag=tag), self.assertRaises(ValueError):
                self.manifest(row(path.name, **pin(data)), 'windows', backend)

    def test_path_or_source_suffix_cannot_hide_wrong_backend_or_format(self):
        for suffix, magic in FORMATS.items():
            mixed = 'v2.program' + suffix.upper()
            wrong = b'CGGM' if magic == b'CGMP' else b'CGMP'
            for path, source in ((mixed, 'local.bin'), ('runtime.bin', mixed), ('asset' + suffix, mixed)):
                item = row(path, source=source, required=False, fallback='omit', load='external')
                file = self.root / source
                file.write_bytes(package(magic, 2))
                result = self.manifest(item, 'linux', 'vulkan')
                self.assertNotIn('source', result['resources'][0])
                with self.assertRaises(ValueError):
                    self.manifest(item)
                with self.assertRaises(ValueError):
                    self.manifest(dict(item, backend='dx12', redistributable=False), inventory=True)
                file.write_bytes(package(wrong))
                with self.assertRaises(ValueError):
                    self.manifest(item, inventory=True)

    def test_conflicting_suffixes_and_only_last_suffix_matters(self):
        source = self.root / 'cache.CgMeSh'
        with self.assertRaises(ValueError):
            self.manifest(row('scene.CgGrApH', source=source.name, required=False, fallback='omit'))
        for magic in (b'CGMP', b'CGGM'):
            source.write_bytes(package(magic))
            with self.assertRaises(ValueError):
                self.manifest(row('scene.CgGrApH', source=source.name))
        # Plain documents and backups with shader-like names are not shader packages.
        source = self.root / 'cache.cgmesh.txt'
        source.write_bytes(b'notes')
        result = self.manifest(row('shaders.cgcompute/scene.cggraph.bak', source=source.name), 'macos', 'metal')
        self.assertEqual(result['totals']['present_bytes'], 5)

    def test_malformed_records_group_and_unselected_backend_are_checked_even_with_valid_pin(self):
        path = self.root / 'count.cgcompute'
        valid = package(b'CGCP', 2)
        invalid = [valid[:12], valid[:-1], valid + b'x', valid[:-1] + b'!', package(b'CGCP', group=48),
                   valid[:12] + pack('<I', 3) + valid[16:], valid[:16] + pack('<I', 1) + valid[20:]]
        # Recompute the outer checksum for bad stage headers. Also corrupt a
        # non-selected v1 DX stage: inventorying Vulkan must still catch it.
        for target, tag, prefix in ((None, 1, b'BAD!'), (None, 3, b'DXBC' + bytes(24)),
                                    (2, 4, b'BAD!'), (2, 6, pack('<II', 0x07230203, 0x00010600))):
            invalid.append(package(b'CGCP', target, corrupt=lambda n, s: prefix + s[len(prefix):] if n == tag else s))
        for i, data in enumerate(invalid):
            path.write_bytes(data)
            with self.subTest(case=i), self.assertRaises(ValueError):
                self.manifest(row(path.name, **pin(data)), 'linux', 'vulkan', inventory=True)

    def test_missing_optional_and_pin_semantics(self):
        data = package(b'CGMP', 2)
        item = row('model.cgmesh', source='cache.bin', required=False, load='on-demand', fallback='hide', **pin(data))
        missing = self.manifest(item)
        entry, = missing['resources']
        self.assertEqual((entry['status'], entry['size'], entry['sha256']), ('missing-optional', None, None))
        self.assertEqual(entry['expected'], pin(data))
        self.assertEqual(missing['totals']['complete_bytes'], len(data))
        with self.assertRaises(ValueError):
            self.manifest(dict(item, required=True))
        (self.root / 'cache.bin').write_bytes(data)
        self.assertEqual(self.manifest(item, 'linux', 'vulkan')['totals']['present_bytes'], len(data))
        for change in (dict(size=len(data) + 1), dict(sha256='a' * 64)):
            with self.assertRaises(ValueError):
                self.manifest(dict(item, **change), 'linux', 'vulkan', inventory=True)


if __name__ == '__main__':
    unittest.main()
