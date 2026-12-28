"""Exercise the map workflow with synthetic linker output. No native process required."""
from contextlib import redirect_stderr
from hashlib import sha256
from io import StringIO
import json
import os
from pathlib import Path
from subprocess import CompletedProcess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_links_test import fixture
from studio_pe_test import image
from studio_size_test import imports

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import studio_size
from size_tools.studio_build import build

SYMBOLS = b""" Address Publics by Value Rva+Base Lib:Object
 0001:00000010       test   0000000140001010 f   b.obj
 Static symbols
"""


class MapFixture(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()
        self.maps = self.root / 'map evidence'
        self.json = self.root / 'inventory.json'
        self.args = ['--build', '--maps', str(self.maps), '--output', str(self.json)]
        self.graph = self.root / 'build.ninja'
        self.graph.write_bytes(fixture().encode())
        metadata = dict(graph_sha256=sha256(self.graph.read_bytes()).hexdigest())
        for line in self.graph.read_text().splitlines():
            if line.startswith('build '):
                exe = self.root / line.split()[1]
                exe.parent.mkdir(parents=True)
                exe.write_bytes(image(1))
        (self.root / 'link.exe').touch()
        self.changed = None
        self.overrides = {}
        for mock in (patch('studio_size.studio_build.build', return_value=(self.root / 'bin', metadata)),
                     patch('studio_size.shutil.which', return_value=str(self.root / 'dumpbin.exe')),
                     patch('size_tools.windows.subprocess.check_output', side_effect=imports),
                     patch('size_tools.studio_maps.subprocess.run', side_effect=self.link),
                     patch.dict(os.environ, LIB='fixture')):
            mock.start()
            self.addCleanup(mock.stop)

    def link(self, command, cwd, stdout, timeout):
        self.assertEqual(cwd, self.root)
        self.assertEqual(command[:2] + command[3:4], [self.root / 'link.exe', '/nologo', '/MAP'])
        self.assertEqual(command[4][0], '@')
        rsp = Path(command[4][1:])
        objects = rsp.read_text('utf-8-sig').splitlines()
        self.assertEqual(objects[-1], 'obj/cgpui_ui/b.obj')
        exe = Path(command[2].removeprefix('/OUT:'))
        self.assertEqual(exe.parent, rsp.parent)
        self.assertNotIn('bin', exe.relative_to(self.root).parts)
        if exe.stem == 'lab_empty':
            self.assertEqual(command[5], 'shell32.lib')
            self.assertEqual(command.count('gdi32.lib'), 2)
            self.assertNotIn('xaudio2.lib', command)
        data = image(2)
        exe.write_bytes(data[:-1] + b'x' if self.changed == exe.stem else data)
        exe.with_suffix('.map').write_bytes(self.overrides.get(exe.stem, SYMBOLS))
        return CompletedProcess(command, 0, b'')

    def reject(self, target, feature, *symbols):
        for symbol in symbols:
            with self.subTest(symbol=symbol), redirect_stderr(StringIO()) as err:
                self.overrides[target] = SYMBOLS + b' 0001:00000020 ' + symbol + b'\n'
                self.assertEqual(studio_size.main(self.args), 2)
                self.assertIn(f'{target}: retained optional {feature}', err.getvalue())
                self.assertFalse(self.maps.exists() or self.json.exists())
        return self.overrides.pop(target)


class StudioMapsTests(MapFixture):
    def test_publish_only_verified_maps(self):
        self.assertEqual(studio_size.main(self.args), 0)
        report = json.loads(self.json.read_bytes())
        self.assertEqual(len(report['maps']), 11)
        self.assertEqual(len(list(self.maps.iterdir())), 11)
        for name, row in report['maps'].items():
            self.assertEqual(row['filename'], name + '.map')
            self.assertEqual(row['map_sha256'], sha256((self.maps / row['filename']).read_bytes()).hexdigest())
            self.assertEqual(row['normalized_pe_sha256'], sha256(image(0)).hexdigest())
            self.assertEqual(row['symbols']['function_rows_by_owner'], {'cgpui_ui': 1})
        self.assertFalse(list(self.root.rglob('*.rsp')))
        self.assertEqual((self.root / 'bin/component-lab/lab_empty.exe').read_bytes(), image(1))

    def test_no_partial_maps_or_report_on_mismatch_or_changed_graph(self):
        with redirect_stderr(StringIO()):
            self.changed = 'lab_studio'
            self.assertEqual(studio_size.main(self.args), 2)
            self.changed = None
            self.graph.write_bytes(self.graph.read_bytes() + b'\n')
            self.assertEqual(studio_size.main(self.args), 2)
        self.assertFalse(self.maps.exists())
        self.assertFalse(self.json.exists())

    def test_default_chart_must_not_retain_the_optional_packer(self):
        self.reject('lab_charts', 'chart packer', b'helper 0000000140001020 f Compact_Upload.obj',
                    b'data 0000000140001020 atlas:compact_upload.obj',
                    b'?set_compact_uploads@Chart@charts@cgpui@@QEAAX_N@Z 0000000140001020 f b.obj',
                    b'??0StripAtlas@?A0x4409c901@charts@cgpui@@QEAA@XZ 0000000140001020 f b.obj')
        self.overrides['lab_charts'] = SYMBOLS.replace(b'test ', b'StripAtlas@unrelated@@ ')
        self.assertEqual(studio_size.main(self.args), 0)

    def test_only_standalone_player_loads_srt_files(self):
        self.overrides['lab_media'] = self.reject('lab_studio', 'SRT parser',
            b'helper 0000000140001020 f subtitles_srt.obj', b'data 0000000140001020 media:Subtitles_SRT.obj',
            b'?parse_srt@Subtitles@media@cgpui@@SA 0000000140001020 f b.obj')
        self.assertEqual(studio_size.main(self.args), 0)

    def test_require_new_destination_checked_build_and_unmodified_flags(self):
        with redirect_stderr(StringIO()):
            self.assertEqual(studio_size.main(['--bin', str(self.root / 'bin'), *self.args[1:]]), 2)
            self.maps.mkdir()
            self.assertEqual(studio_size.main(self.args), 2)
        self.assertFalse(self.json.exists())
        with patch.dict(os.environ, LINK='other.lib'), self.assertRaisesRegex(ValueError, 'overrides'):
            build()


if __name__ == '__main__':
    unittest.main()
