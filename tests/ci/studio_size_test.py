"""Standalone B4 inventory tests. Simulate mcpp and dumpbin; parse real section tables."""
from contextlib import redirect_stderr, redirect_stdout
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
from struct import pack_into
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import studio_size
from size_tools.compare import configuration


def image(raw=512, *, cpu=0x8664, dll=False):
    data = bytearray(512 + raw)
    data[:2] = b'MZ'
    pack_into('<I', data, 60, 64)
    pack_into('<4sHH', data, 64, b'PE\0\0', cpu, 1)
    pack_into('<HHH', data, 84, 240, 0x2022 if dll else 0x22, 0x20b)
    pack_into('<8sIIII', data, 328, b'.text', 8192, 4096, raw, 512)
    return bytes(data)


def imports(command, timeout):
    assert Path(command[0]).name == 'dumpbin.exe'
    assert command[1:3] == ['/nologo', '/dependents']
    extra = {'lab_media': b'MFPLAT.dll\n', 'lab_dock': b'dock.dll\n',
             'lab_studio': b'mfplat.DLL\nSTUDIO.dll\n'}
    return b' KERNEL32.dll\n' + extra.get(command[-1].stem, b'')


class StudioSizeTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()
        self.bin = self.root / 'Release bin'
        self.output = self.root / 'inventory.json'
        self.args = ['--bin', str(self.bin), '--output', str(self.output)]
        for name in ('dock', 'data_grid', 'charts', 'dates', 'markdown', 'pdf', 'maps',
                     'media', 'scene3d', 'studio', 'empty'):
            package = 'component-lab' if name == 'empty' else 'example-' + name.replace('_', '-')
            directory = self.bin / package
            directory.mkdir(parents=True)
            payload = image({'empty': 1024, 'studio': 2048}.get(name, 512))
            (directory / f'lab_{name}.exe').write_bytes(payload)
        for mock in (patch('studio_size.shutil.which', return_value='dumpbin.exe'),
                     patch('size_tools.windows.subprocess.check_output', side_effect=imports)):
            mock.start()
            self.addCleanup(mock.stop)

    def test_inventory_is_not_a_schema_one_baseline(self):
        with redirect_stdout(StringIO()) as output:
            self.assertEqual(studio_size.main(self.args[:2]), 0)
        result = json.loads(output.getvalue())
        self.assertEqual(result['schema'], 'cgpui.studio-pe/v1')
        self.assertEqual(result['status'], 'inventory_only')
        self.assertNotIn('build', result)
        self.assertIsNone(result['external_pdfium'])
        with self.assertRaises(ValueError):
            configuration(result)
        rows = result['consumers']
        self.assertEqual(len(rows), 11)
        self.assertEqual(rows['lab_empty']['role'], 'empty')
        self.assertEqual(rows['lab_data_grid']['role'], 'single')
        self.assertEqual(rows['lab_data_grid']['delta_vs_empty_bytes'], -512)
        studio = rows['lab_studio']
        self.assertEqual(studio['role'], 'combined')
        self.assertEqual(studio['exe_bytes'], 2560)
        self.assertEqual(studio['exe_sha256'], sha256(image(2048)).hexdigest())
        self.assertEqual(studio['pe']['other_file_bytes'], 512)
        self.assertEqual(studio['pe_vs_empty']['section_delta_bytes'], {'.text': 1024})
        self.assertEqual(studio['pe_vs_empty']['added_imports'], ['mfplat.dll', 'studio.dll'])
        comparison = result['studio_vs_singles']
        self.assertEqual(comparison['added_imports_vs_union'], ['studio.dll'])
        self.assertEqual(comparison['removed_imports_vs_union'], ['dock.dll'])
        self.assertEqual(comparison['exe_delta_by_single_bytes']['lab_dock'], 1536)

    def test_release_mode_binds_build_evidence(self):
        metadata = dict(profile='release', triple='x86_64-pc-windows-msvc')
        with patch('studio_size.studio_build.build', return_value=(self.bin, metadata)) as build:
            self.assertEqual(studio_size.main(['--build', *self.args[2:]]), 0)
            build.assert_called_once_with()
        result = json.loads(self.output.read_bytes())
        self.assertEqual(result['build'], metadata)
        self.assertEqual(result['status'], 'inventory_only')
        self.assertNotIn('caller-supplied', ' '.join(result['limitations']))

    def test_no_checked_report_on_forbidden_imports_or_wrong_target(self):
        metadata = dict(profile='release', triple='x86_64-pc-windows-msvc')
        args = ['--build', *self.args[2:]]
        with (patch('studio_size.studio_build.build', return_value=(self.bin, metadata)),
              redirect_stderr(StringIO())):
            for name, dll in [('lab_empty', 'MFReadWrite'), ('lab_pdf', 'PDFium'),
                              ('lab_studio', 'Slang'), ('lab_dock', 'XAudio2_9')]:
                def injected(command, timeout):
                    extra = (dll + '.DLL\n').encode() if command[-1].stem == name else b''
                    return imports(command, timeout) + extra
                with (self.subTest(name=name),
                      patch('size_tools.windows.subprocess.check_output', side_effect=injected)):
                    self.assertEqual(studio_size.main(args), 2)
                    self.assertFalse(self.output.exists())
            for exe in self.bin.glob('*/*.exe'):
                exe.write_bytes(image(cpu=0x14c))
            self.assertEqual(studio_size.main(args), 2)
            self.assertFalse(self.output.exists())

    def test_pdfium_is_separate_and_output_is_exclusive(self):
        sidecar = self.root / 'pdfium.dll'
        sidecar.write_bytes(image(4096, dll=True))
        self.assertEqual(studio_size.main([*self.args, '--pdfium', str(sidecar)]), 0)
        original = self.output.read_bytes()
        result = json.loads(original)
        self.assertEqual(result['external_pdfium']['file_bytes'], 4608)
        self.assertEqual(result['consumers']['lab_studio']['delta_vs_empty_bytes'], 1024)
        with redirect_stderr(StringIO()):
            self.assertEqual(studio_size.main(self.args), 2)
        self.assertEqual(original, self.output.read_bytes())

    def test_no_publication_for_invalid_or_mixed_inputs(self):
        sidecar = self.root / 'pdfium.dll'
        exe = self.bin / 'example-data-grid' / 'lab_data_grid.exe'
        with redirect_stderr(StringIO()):
            for data in (b'bad', image(), image(cpu=0x14c, dll=True)):
                sidecar.write_bytes(data)
                self.assertEqual(studio_size.main([*self.args, '--pdfium', str(sidecar)]), 2)
            for data in (b'MZ', image(dll=True), image(cpu=0x14c)):
                exe.write_bytes(data)
                self.assertEqual(studio_size.main(self.args), 2)
            exe.rename(exe.with_name('lab_grid.exe'))
            self.assertEqual(studio_size.main(self.args), 2)
        self.assertFalse(self.output.exists())


if __name__ == '__main__':
    unittest.main()
