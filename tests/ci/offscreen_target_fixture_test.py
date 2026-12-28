"""Single-target envelopes retain their original v1 stage IDs and payloads."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
from struct import pack
from tempfile import TemporaryDirectory
import unittest

from offscreen_consumers_fixture_test import binaries, encode
import check_offscreen_consumers as offscreen
from offscreen_packages import external_payloads


MESH = ('dx_vs', 'dx_ps', 'vk_vs', 'vk_ps')
COMPUTE = ('dx_cs', 'dx_vs', 'dx_ps', 'vk_cs', 'vk_vs', 'vk_ps')
PACKS = {b'CGMP': MESH, b'CGCP': COMPUTE, b'CGGM': MESH}


def stages(magic):
    return [magic * 11 + bytes([tag + 1]) * 4 for tag in range(len(PACKS[magic]))]


def legacy(magic):
    return encode(stages(magic), 64 if magic == b'CGCP' else None, magic=magic)


def targeted(magic, target):
    # Slice independently encoded v1 records without rewriting their tags or checksums.
    v1 = legacy(magic)
    offset = 12 if magic == b'CGCP' else 8
    middle = (offset + len(v1)) // 2
    records = v1[offset:middle] if target == 1 else v1[middle:]
    return magic + pack('<I', 2) + v1[8:offset] + pack('<I', target) + records


class TargetPackages(unittest.TestCase):
    def setUp(self):
        self.folder = Path(self.enterContext(TemporaryDirectory()))
        self.file = self.folder / 'input'

    def test_v1_and_v2_stage_identity(self):
        for magic, names in PACKS.items():
            self.file.write_bytes(legacy(magic))
            items = list(zip(names, stages(magic)))
            self.assertEqual(list(external_payloads(self.file, magic, names).items()), items)
            for target in (1, 2):
                self.file.write_bytes(targeted(magic, target))
                actual = external_payloads(self.file, magic, names)
                half = len(items) // 2
                self.assertEqual(list(actual.items()), items[(target - 1) * half:target * half])

    def test_malformed_headers_records_and_wrong_target(self):
        for magic, names in PACKS.items():
            for target in (1, 2):
                good = targeted(magic, target)
                end = 16 if magic == b'CGCP' else 12
                head, records = good[:end], good[end:]
                wrong = targeted(magic, 3 - target)[end:]
                invalid = [good[:i] for i in range(end + 12)]
                invalid.extend(head[:-4] + pack('<I', bad) + records for bad in (0, 3, 0xffffffff))
                invalid.extend([good[:-1], good + b'!', good[:-1] + b'\0', head + wrong,
                                head + wrong[:60] + records[60:], head + records[60:] + records[:60],
                                head + records[:60] + records, head + records[:-60], good + wrong,
                                head + records[:4] + pack('<I', 0xffffffff) + records[8:],
                                magic + pack('<I', 3) + good[8:], b'XXXX' + good[4:]])
                if magic == b'CGCP':
                    invalid.append(good[:8] + pack('<I', 48) + good[12:])
                for i, data in enumerate(invalid):
                    self.file.write_bytes(data)
                    with self.subTest(magic=magic, target=target, case=i), self.assertRaises(ValueError):
                        external_payloads(self.file, magic, names)

    def test_linux_requires_vulkan_in_every_package(self):
        args = binaries(self.folder, offscreen.WITH_GRAPH, False)
        files = [Path(args[-1]), self.folder / 'compute', self.folder / 'graph']
        args.extend(['--compute', str(files[1]), '--graph', str(files[2])])
        with redirect_stdout(StringIO()), redirect_stderr(StringIO()):
            for path, magic in zip(files, PACKS):
                path.write_bytes(legacy(magic))
            for path, magic in zip(files, PACKS):
                path.write_bytes(targeted(magic, 1))
                self.assertEqual(offscreen.main(args), 2)
                path.write_bytes(targeted(magic, 2))
                self.assertEqual(offscreen.main(args), 0)
            exe = self.folder / 'bin/tests-render-graph/lab_graph_probe'
            exe.write_bytes(exe.read_bytes() + stages(b'CGGM')[-1])
            self.assertEqual(offscreen.main(args), 1)

    def test_metal_mesh_never_selected_for_windows_or_linux(self):
        from resource_shader_fixture_test import metal
        for windows in (True, False):
            folder = self.folder / ('win' if windows else 'linux')
            folder.mkdir()
            args = binaries(folder, offscreen.CONSUMERS, windows)
            mesh = Path(args[-1])
            mesh.write_bytes(b'CGMP' + metal()[4:])
            self.assertEqual(list(offscreen.mesh_payloads(mesh)), ['msl_vs', 'msl_ps'])
            with redirect_stderr(StringIO()) as errors:
                self.assertEqual(offscreen.main(args), 2)
            self.assertIn('Metal programs require a macOS consumer', errors.getvalue())

    def test_metal_compute_never_selected_for_windows_or_linux(self):
        from resource_shader_fixture_test import metal_compute
        for windows in (True, False):
            folder = self.folder / ('win' if windows else 'linux')
            folder.mkdir()
            args = binaries(folder, offscreen.WITH_COMPUTE, windows)
            compute = folder / 'count.cgcompute'
            compute.write_bytes(metal_compute())
            self.assertEqual(list(offscreen.compute_payloads(compute)), ['msl_cs', 'msl_vs', 'msl_ps'])
            with redirect_stderr(StringIO()) as errors:
                self.assertEqual(offscreen.main([*args, '--compute', str(compute)]), 2)
            self.assertIn('Metal programs require a macOS consumer', errors.getvalue())

    def test_metal_graph_never_selected_for_windows_or_linux(self):
        from resource_shader_fixture_test import metal_graph
        for windows in (True, False):
            folder = self.folder / ('win' if windows else 'linux')
            folder.mkdir()
            args = binaries(folder, offscreen.WITH_GRAPH, windows)
            compute = folder / 'count.cgcompute'
            compute.write_bytes(legacy(b'CGCP'))
            graph = folder / 'copy.cggraph'
            graph.write_bytes(metal_graph())
            self.assertEqual(list(offscreen.graph_payloads(graph)), ['msl_vs', 'msl_ps'])
            with redirect_stderr(StringIO()) as errors:
                self.assertEqual(offscreen.main([*args, '--compute', str(compute), '--graph', str(graph)]), 2)
            self.assertIn('Metal programs require a macOS consumer', errors.getvalue())

    def test_windows_accepts_either_backend_and_detects_leaks(self):
        args = binaries(self.folder, offscreen.WITH_GRAPH, True)
        files = [Path(args[-1]), self.folder / 'compute', self.folder / 'graph']
        args.extend(['--compute', str(files[1]), '--graph', str(files[2])])
        exe = self.folder / 'bin/hello-window/hello_window.exe'
        clean = exe.read_bytes()
        with redirect_stdout(StringIO()):
            for target in (1, 2):
                for path, magic in zip(files, PACKS):
                    path.write_bytes(targeted(magic, target))
                self.assertEqual(offscreen.main(args), 0)
                for magic in PACKS:
                    exe.write_bytes(clean + stages(magic)[0 if target == 1 else -1])
                    self.assertEqual(offscreen.main(args), 1)
                    exe.write_bytes(clean)


if __name__ == '__main__':
    unittest.main()
