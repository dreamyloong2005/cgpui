"""Seven synthetic arm64 Mach-O controls. No native link or renderer is exercised."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from metal_payloads_fixture_test import macho
from resource_shader_fixture_test import CS, GRAPH_PS, PS, VS, metal, metal_compute, metal_graph, package
import check_metal_consumers as audit

SCENE = 'example-scene3d/lab_scene3d'
FILTER = 'tests-filters/lab_filter_probe'
GRAPH = 'tests-render-graph/lab_graph_probe'
NATIVE = 'tests-native-pass/lab_native_probe'
PLAIN = ('hello-window/hello_window', 'tests-meshes/lab_mesh_probe', 'tests-compute/lab_compute_probe')


def stages(kind, *, require_metal):
    if not require_metal:
        raise AssertionError('macOS requires both fixed MSL pairs')
    return {kind + '_' + slot: ('fixed/' + kind + '/' + slot).encode()
            for slot in ('vertex_metal', 'fragment_metal', 'shader_spirv', 'dxil')}


class MetalConsumers(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))
        self.enterContext(patch.object(audit, 'payloads', side_effect=stages))
        self.bin = self.root / 'bin'
        self.g1 = b'fixed/scene/vertex_metal fixed/scene/fragment_metal'
        self.s2 = b'fixed/filter/vertex_metal fixed/filter/fragment_metal'
        self.inline = audit.native_payloads()['native_inline_metal']
        self.images = {SCENE: self.g1, FILTER: self.s2, GRAPH: self.s2, NATIVE: self.inline,
                       **dict.fromkeys(PLAIN, b's6_vertex s6_fragment')}
        for name, data in self.images.items():
            path = self.bin / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(macho() + data)
        self.args = [str(self.bin)]
        self.sources = set()

        def add(name, blob, *sources):
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(blob)
            self.args.append(str(path))
            self.sources.update(sources)

        for i in (b'A', b'B'):
            vertex, fragment = (source.replace(b'{}', b'{/*' + i + b'*/}') for source in (VS, PS))
            add(i.decode() + '/draw.cgmesh', b'CGMP' + metal(vertex, fragment)[4:], vertex, fragment)
        self.args.append('--compute')
        for group in (64, 32, 128):
            kernel = CS.replace(b'64', str(group).encode())
            add(f'{group}.cgcompute', metal_compute(kernel, group=group), kernel, VS, PS)
        self.args.append('--graph')
        for i in (b'C', b'D'):
            fragment = GRAPH_PS + b'//' + i + b'\n'
            add(i.decode() + '/draw.cggraph', metal_graph(VS, fragment), VS, fragment)

    def verify(self, expected, args=None):
        stream = StringIO()
        with redirect_stdout(stream), redirect_stderr(stream):
            status = audit.main(self.args if args is None else args)
        self.assertEqual(status, expected, stream.getvalue())
        return stream.getvalue()

    def test_seven_native_consumers(self):
        self.assertEqual(set(audit.CONSUMERS), set(self.images))
        original = Path.read_bytes
        with patch.object(Path, 'read_bytes', autospec=True, side_effect=original) as reads:
            self.verify(0)
            self.assertCountEqual([call.args[0] for call in reads.call_args_list], [self.bin / p for p in self.images])
        for name in self.images:
            path = self.bin / name
            good = path.read_bytes()
            for bad in (b'MZ', macho(cpu=0x01000007), macho(kind=6)):
                path.write_bytes(bad + self.images[name])
                self.verify(2)
            path.unlink()
            self.verify(2)
            path.write_bytes(good)

    def test_fixed_stages_match_only_their_consumers(self):
        for name, clean in self.images.items():
            path = self.bin / name
            for extra in (self.g1, self.s2, b'fixed/scene/shader_spirv', b'fixed/filter/dxil'):
                path.write_bytes(macho() + clean + extra)
                self.verify(1)
            if name in (SCENE, FILTER, GRAPH):
                path.write_bytes(macho() + clean.split()[0])
                self.verify(1)
            path.write_bytes(macho() + clean)

    def test_external_stages_never_embedded(self):
        for name, clean in self.images.items():
            path = self.bin / name
            for stage in self.sources:
                for padding in {b'', b' ' * (-len(stage) % 4)}:
                    path.write_bytes(macho() + clean + stage + padding)
                    with self.subTest(name=name, stage=stage, padding=len(padding)):
                        self.assertIn('expected 0, found 1', self.verify(1))
            path.write_bytes(macho() + clean)

    def test_native_inline_ownership(self):
        self.assertIn(b'vertex float4 s6_vertex(', self.inline)
        self.assertIn(b'fragment float4 s6_fragment(', self.inline)
        for name, clean in self.images.items():
            path = self.bin / name
            for payload in audit.native_payloads().values():
                path.write_bytes(macho() + clean + payload)
                self.verify(1)
            path.write_bytes(macho() + clean)
        (self.bin / NATIVE).write_bytes(macho() + b's6_vertex s6_fragment')
        self.verify(1)
        source = audit.NATIVE.read_bytes()
        with patch.object(audit, 'NATIVE', self.root / 'probe_metal.mm'):
            for bad in (b'', source * 2, source.replace(b'float4 s6_vertex', b'float4 other')):
                audit.NATIVE.write_bytes(bad)
                self.verify(2)

    def test_reject_wrong_program_sets(self):
        for index, other in ((1, 2), (4, 5), (8, 9), (1, 8), (4, 1), (8, 4)):
            args = list(self.args)
            args[index] = args[other]
            self.verify(2, args)
        self.verify(2, [*self.args, '--graph', *self.args[-2:]])
        self.verify(2, [*self.args, '--compute', *self.args[4:7]])
        for i, wrong in ((1, package(b'CGMP', 1)), (4, package(b'CGCP', 2)),
                         (8, package(b'CGGM')), (5, metal_compute(fragment=PS + b'//other')),
                         (1, Path(self.args[2]).read_bytes()), (8, Path(self.args[9]).read_bytes())):
            path = Path(self.args[i])
            saved = path.read_bytes()
            path.write_bytes(wrong)
            self.verify(2)
            path.write_bytes(saved)


if __name__ == '__main__':
    unittest.main()
