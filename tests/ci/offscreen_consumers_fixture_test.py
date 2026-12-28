from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from struct import pack
from tempfile import TemporaryDirectory
import unittest

from scene_consumers_fixture_test import graph
import check_offscreen_consumers as offscreen


def encode(stages, group=None, *, magic=b'CGMP'):
    header = pack('<4sII', b'CGCP', 1, group) if group else pack('<4sI', magic, 1)
    return header + b''.join(pack('<III', i, len(data), offscreen.checksum(data)) + data
                             for i, data in enumerate(stages, 1))


def binaries(folder, consumers, windows):
    header = (b'MZ' + bytes(58) + pack('<I', 64) + b'PE\0\0' if windows else
              b'\x7fELF\x02\x01' + bytes(80))
    (folder / 'build.ninja').write_text(graph(windows, consumers), encoding='utf-8')
    for name, packages in consumers.items():
        exe = folder / 'bin' / (name + ('.exe' if windows else ''))
        exe.parent.mkdir(parents=True, exist_ok=True)
        data = header
        for kind, owner in (('scene', 'scene-pass'), ('filter', 'image-filter')):
            if owner in packages:
                data += b''.join(v for k, v in offscreen.payloads(kind).items()
                                 if windows or k.endswith('_spirv'))
        exe.write_bytes(data)
    package = folder / 'shader.cgmesh'
    package.write_bytes(encode([bytes([i]) * 32 for i in range(1, 5)]))
    return ['--platform', 'windows' if windows else 'linux', str(folder), str(package)]


class OffscreenConsumers(unittest.TestCase):
    def test_native_adapters_are_independent(self):
        for windows, platform in ((True, 'windows'), (False, 'linux')):
            with self.subTest(platform=platform), TemporaryDirectory() as tmp, redirect_stdout(StringIO()):
                adapters = ('native-pass', 'native-vulkan') + (('native-dx12',) if windows else ())
                consumers = {**offscreen.CONSUMERS, offscreen.NATIVE_PROBE: adapters}
                folder = Path(tmp)
                args = binaries(folder, consumers, windows) + ['--native']
                self.assertEqual(offscreen.main(args), 0)
                text = graph(windows, consumers)
                for name in (offscreen.NATIVE_PROBE, 'hello-window/hello_window'):
                    extra = {**consumers, name: (*consumers[name], 'native-metal')}
                    with self.assertRaises(ValueError):
                        offscreen.inventory(graph(windows, extra), platform, consumers)
                suffix = '.obj' if windows else '.o'
                for package in adapters:
                    source = package.replace('-', '_')
                    path = 'native' if package == 'native-pass' else source
                    obj = f'obj/cgpui_{package}/a1/__ws/src/renderer/{path}/{source}{suffix}'
                    self.assertIn(obj, text)
                    for bad in (text.replace(obj, ''), text.replace('main' + suffix, 'main' + suffix + ' ' + obj, 1)):
                        with self.assertRaises(ValueError):
                            offscreen.inventory(bad, platform, consumers)
                if not windows:
                    extra = {**consumers, offscreen.NATIVE_PROBE: (*adapters, 'native-dx12')}
                    with self.assertRaises(ValueError):
                        offscreen.inventory(graph(False, extra), platform, consumers)

    def test_cross_link_and_payloads(self):
        with TemporaryDirectory() as tmp, redirect_stdout(StringIO()):
            folder = Path(tmp)
            good = graph(False, offscreen.CONSUMERS)
            args = binaries(folder, offscreen.CONSUMERS, False)
            package = Path(args[-1])
            self.assertEqual(offscreen.main(args), 0)
            consumer = folder / 'bin/tests-meshes/lab_mesh_probe'
            original = consumer.read_bytes()
            for stage in offscreen.mesh_payloads(package).values():
                consumer.write_bytes(original + stage)
                self.assertEqual(offscreen.main(args), 1)
            for bad in (good.replace('mesh_program.o', 'mesh_other.o'),
                        good.replace('main.o', 'main.o obj/cgpui_mesh-pass/a1/__ws/src/renderer/mesh/mesh_pass.o', 1)):
                with self.assertRaises(ValueError):
                    offscreen.inventory(bad, 'linux', offscreen.CONSUMERS)
            package.write_bytes(package.read_bytes()[:-1])
            with self.assertRaises(ValueError):
                offscreen.mesh_payloads(package)

    def test_s4_graph(self):
        full = offscreen.WITH_COMPUTE
        text = graph(False, full)
        inventory = offscreen.inventory(text, 'linux', full)
        for target, counts in inventory.items():
            self.assertEqual(bool(counts['compute']), target.endswith('lab_compute_probe'))
        obj = 'obj/cgpui_compute/a1/__ws/src/renderer/compute/compute_pass.o'
        self.assertIn(obj, text)
        for bad in (graph(False, offscreen.CONSUMERS), text.replace(obj, ''),
                    text.replace('main.o', 'main.o ' + obj, 1),
                    text.replace('main.o', 'main.o ' + obj.replace('cgpui_compute', 'cgpui_ui'), 1),
                    text.replace(obj, obj + ' ' + obj.replace('a1', 'a2'))):
            with self.assertRaises(ValueError):
                offscreen.inventory(bad, 'linux', full)
        # A normal four-consumer build must also reject a compute object.
        with self.assertRaises(ValueError):
            offscreen.inventory(text.replace('main.o', 'main.o ' + obj, 1), 'linux', offscreen.CONSUMERS)

    def test_s4_stages_and_shared_fullscreen_vertex(self):
        fixed = offscreen.payloads('filter')
        for windows in (True, False):
            with self.subTest(windows=windows), TemporaryDirectory() as tmp, redirect_stdout(StringIO()):
                folder = Path(tmp)
                args = binaries(folder, offscreen.WITH_COMPUTE, windows)
                shaders = [bytes([i]) * 48 for i in range(8, 14)]
                # Real S4 shaders share only the two fullscreen vertex stages with S2.
                shaders[1], shaders[4] = fixed['filter_vertex_dxil'], fixed['filter_vertex_shader_spirv']
                for size in (32, 128):
                    package = folder / f'compute{size}.cgcompute'
                    shaders[0] = bytes([size]) * 48
                    package.write_bytes(encode(shaders, size))
                    args.extend(['--compute', str(package)])
                self.assertEqual(offscreen.main(args), 0)
                for name in offscreen.WITH_COMPUTE:
                    exe = folder / 'bin' / (name + ('.exe' if windows else ''))
                    clean = exe.read_bytes()
                    for stage in (*shaders, bytes([32])*48):
                        exe.write_bytes(clean + stage)
                        self.assertEqual(offscreen.main(args), 1, name)
                    exe.write_bytes(clean)

    def test_s4_package_rejection(self):
        stages = [bytes([i]) * 32 for i in range(1, 7)]
        good = encode(stages, 64)
        with TemporaryDirectory() as tmp:
            file = Path(tmp) / 'shader.cgcompute'
            for bad in (good[:8], good[:-1], good + b'x', encode(stages, 48), encode(stages[:4]),
                        good[:-1] + b'9', good[:12] + pack('<I', 4) + good[16:]):
                file.write_bytes(bad)
                with self.assertRaises(ValueError):
                    offscreen.compute_payloads(file)


if __name__ == '__main__':
    unittest.main()
