"""S5 link ownership and external shader checks on synthetic PE and ELF consumers."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
from struct import pack
from tempfile import TemporaryDirectory
import unittest

from scene_consumers_fixture_test import graph, scene
from offscreen_consumers_fixture_test import binaries, encode
import check_offscreen_consumers as offscreen

PROBE = 'tests-render-graph/lab_graph_probe'


def graph_stages(variant):
    # Both graph programs use identical VS bytes, different PS bytes.
    return [bytes([i]) * 64 for i in (51, 52 + variant, 61, 62 + variant)]


class GraphConsumers(unittest.TestCase):
    def test_s5_ownership_and_leaks(self):
        full = offscreen.WITH_GRAPH
        text = graph(False, full)
        inventory = scene.inventory(text, 'linux', full)
        self.assertEqual({k for k, n in inventory['bin/' + PROBE].items() if n},
                         {'render-graph', 'image-filter', 'mesh-pass', 'compute'})
        for target, counts in inventory.items():
            self.assertEqual(bool(counts['render-graph']), target == 'bin/' + PROBE)
        row = next(line for line in text.splitlines() if 'bin/' + PROBE in line)
        obj = 'obj/cgpui_render-graph/a1/__ws/src/renderer/graph/render_graph.o'
        self.assertIn(obj, row)
        missing = [next(word for word in row.split() if word.startswith('obj/cgpui_' + kind + '/'))
                   for kind in full[PROBE]]
        for bad in ('', *(row.replace(word, '') for word in missing),
                    row.replace(obj, obj.replace('cgpui_render-graph', 'cgpui_ui')),
                    row + ' ' + obj.replace('a1/', 'a2/'),
                    row + ' obj/cgpui_scene-pass/a1/__ws/src/renderer/scene/scene_pass.o'):
            with self.assertRaises(ValueError):
                scene.inventory(text.replace(row, bad), 'linux', full)
        # The optional package must remain absent even without --graph.
        for consumers in (scene.CONSUMERS, offscreen.CONSUMERS, offscreen.WITH_COMPUTE):
            good = graph(False, consumers)
            for line in good.splitlines():
                if line.startswith('build bin/'):
                    for leak in (obj, obj.replace('cgpui_render-graph', 'cgpui_renderer')):
                        with self.assertRaises(ValueError):
                            scene.inventory(good.replace(line, line + ' ' + leak), 'linux', consumers)

    def test_s5_stages_and_fixed_filters(self):
        fixed = offscreen.payloads('filter')
        for windows in (True, False):
            with self.subTest(windows=windows), TemporaryDirectory() as tmp, redirect_stdout(StringIO()):
                folder = Path(tmp)
                args = binaries(folder, offscreen.WITH_GRAPH, windows)
                stages = [bytes([i]) * 48 for i in range(20, 26)]
                stages[1], stages[4] = fixed['filter_vertex_dxil'], fixed['filter_vertex_shader_spirv']
                compute = folder / 'count.cgcompute'
                compute.write_bytes(encode(stages, 64))
                args.extend(['--compute', str(compute)])
                for variant in (0, 1):
                    # Reusing the basename must not hide the first program.
                    path = folder / str(variant) / 'mesh.cggraph'
                    path.parent.mkdir()
                    path.write_bytes(encode(graph_stages(variant), magic=b'CGGM'))
                    args.extend(['--graph', str(path)])
                self.assertEqual(offscreen.main(args), 0)
                for name in offscreen.WITH_GRAPH:
                    exe = folder / 'bin' / (name + ('.exe' if windows else ''))
                    clean = exe.read_bytes()
                    for stage in set(graph_stages(0) + graph_stages(1)):
                        exe.write_bytes(clean + stage)
                        self.assertEqual(offscreen.main(args), 1, name)
                    if name == PROBE:
                        for stage in (*fixed.values(), *offscreen.payloads().values(), *stages):
                            exe.write_bytes(clean + stage)
                            self.assertEqual(offscreen.main(args), 1)
                        exe.write_bytes(clean.replace(fixed['filter_vertex_shader_spirv'], b''))
                        self.assertEqual(offscreen.main(args), 1)
                    exe.write_bytes(clean)

    def test_s5_without_compute_probe_and_strict_aliases(self):
        with TemporaryDirectory() as tmp, redirect_stdout(StringIO()), redirect_stderr(StringIO()):
            folder = Path(tmp)
            consumers = {**offscreen.CONSUMERS, PROBE: offscreen.WITH_GRAPH[PROBE]}
            args = binaries(folder, consumers, False)
            path = folder / 'copy.cggraph'
            stages = graph_stages(0)
            path.write_bytes(encode(stages, magic=b'CGGM'))
            args.extend(['--graph', str(path)])
            self.assertEqual(offscreen.main(args), 0)
            # The S4/S2 alias rule cannot waive an S5 stage.
            stages[2] = offscreen.payloads('filter')['filter_vertex_shader_spirv']
            path.write_bytes(encode(stages, magic=b'CGGM'))
            self.assertEqual(offscreen.main(args), 1)
            path.write_bytes(encode(stages))
            self.assertEqual(offscreen.main(args), 2)

    def test_s5_package_rejection(self):
        stages = graph_stages(0)
        good = encode(stages, magic=b'CGGM')
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / 'copy.cggraph'
            for bad in (good[:8], encode(stages), encode(stages, 64), good[:-1], good + b'x',
                        good[:-1] + b'!', good[:8] + pack('<I', 2) + good[12:],
                        encode(stages[:-1], magic=b'CGGM'), encode(stages + stages, magic=b'CGGM')):
                path.write_bytes(bad)
                with self.assertRaises(ValueError):
                    offscreen.graph_payloads(path)


if __name__ == '__main__':
    unittest.main()
