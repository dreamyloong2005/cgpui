"""Check the supported mcpp Windows link format without requiring an MSVC installation."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from studio_image_codec_inputs import codec_inputs

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools.studio_build import inspect_build
from size_tools.studio_links import check_graph, check_imports

BASE = ('shell32 user32 gdi32 imm32 ole32 oleaut32 dwrite uiautomationcore uuid dwmapi '
        'uxtheme dcomp advapi32 d3d12 dxgi dxguid d3d11').split()
MEDIA = ['mfplat', 'mfreadwrite', 'mfuuid', 'xaudio2']
SINGLE = dict(dock='dock', data_grid='data-grid viewport', charts='charts raster', dates='dates',
              markdown='markdown', pdf='pdf pdfium resources', maps='maps resources raster example-maps-scene',
              media='media media-player media-win32 media-xaudio', scene3d='scene3d scene-pass')
ARCHIVE = 'obj/cgpui_maps-archive/ca2a3866/__ws/src/maps/'


def libraries(names):
    return ' '.join(name + '.lib' for name in names)


def fixture():
    # In a joint build the global fallback also has the optional libraries.
    result = ['ldflags   = ' + libraries(BASE + MEDIA + ['shcore']),
              'rule cxx_link', '  command = $ld /nologo /OUT:$out @$out.rsp $ldflags $unit_ldflags',
              '  rspfile = $out.rsp', '  rspfile_content = \ufeff$in_newline']
    combined = ' '.join(SINGLE.values()) + ' ' + ' '.join(
        'example-' + n.replace('_', '-') for n in SINGLE if n not in ('media', 'dates', 'maps'))
    for name, deps in dict(empty='', **SINGLE, studio=combined).items():
        package = 'component-lab' if name == 'empty' else 'example-' + name.replace('_', '-')
        owners = ('core app ui platform platform-win32 renderer renderer-win32-composition '
                  'renderer-windows renderer-dx12 renderer-vulkan').split() + [package] + deps.split()
        inputs = ' '.join(f'obj/cgpui_{o}/a1/__ws/src/entry.obj' for o in sorted(set(owners)))
        if name == 'maps':
            inputs += f' {ARCHIVE}archive.obj {ARCHIVE}archive_index.obj'
        result.append(f'build bin/{package}/lab_{name}.exe : cxx_link {inputs} {" ".join(codec_inputs("obj"))} '
                      'obj/vendor_lunasvg/a.obj obj/vendor_plutovg/a.obj obj/cgpui_ui/b.obj '
                      '|| bin/staging/unused.dll')
        if name != 'studio':
            extra = {'media': MEDIA, 'dock': ['shcore']}.get(name, [])
            result.append('  ldflags = ' + libraries(BASE + ['gdi32'] + extra))
            result.append('  c_ldflags = ignored.lib')
    return '\n'.join(result) + '\n'


class StudioLinkTests(unittest.TestCase):
    def test_overrides_and_order_only_dependencies(self):
        objects, libs = check_graph(fixture())
        self.assertEqual(len(objects), 11)
        self.assertEqual(objects['lab_empty']['cgpui_ui'], 2)
        self.assertNotIn('cgpui_media', objects['lab_empty'])
        self.assertIn('cgpui_pdfium', objects['lab_studio'])
        self.assertNotIn('cgpui_example-media', objects['lab_studio'])
        self.assertEqual(libs['lab_empty'], sorted(libraries(BASE).split()))
        self.assertIn('xaudio2.lib', libs['lab_studio'])
        self.assertIn('shcore.lib', libs['lab_dock'])

    def test_only_map_cli_links_zip_reader_and_index(self):
        graph = fixture()
        objects, _ = check_graph(graph)
        self.assertEqual(objects['lab_maps']['cgpui_maps-archive'], 2)
        self.assertIn('cgpui_example-maps-scene', objects['lab_studio'])
        self.assertNotIn('cgpui_maps-archive', objects['lab_studio'])
        self.assertNotIn('cgpui_example-maps', objects['lab_studio'])
        edge = 'lab_studio.exe : cxx_link'
        for extra in [ARCHIVE + 'archive.obj', 'obj/cgpui_example-maps/entry.obj',
                      ARCHIVE.replace('maps-archive', 'maps') + 'archive_index.obj',
                      'obj/cgpui_maps/archive.obj']:
            with self.subTest(extra=extra), self.assertRaisesRegex(ValueError, 'lab_studio'):
                check_graph(graph.replace(edge, f'{edge} {extra}'))
        for missing in ('archive.obj', 'archive_index.obj'):
            obj = ARCHIVE + missing
            for replacement in ('', ARCHIVE + 'unrelated.obj', obj + ' ' + obj):
                with (self.subTest(missing=missing, replacement=replacement),
                      self.assertRaisesRegex(ValueError, 'lab_maps')):
                    check_graph(graph.replace(obj, replacement))

    def test_optional_map_sources_stay_out_of_all_eleven_consumers(self):
        graph = fixture().replace('cgpui_maps/a1/__ws/src/entry', 'cgpui_maps/a1/__ws/src/maps/wire')
        objects, _ = check_graph(graph)
        self.assertFalse({'lab_maps_vector', 'lab_maps_http'} & objects.keys())
        rows = {name: dict(pe=dict(direct_imports=[])) for name in objects}
        check_imports(rows)
        for name in objects:
            edge = f'{name}.exe : cxx_link'
            for provider in ('vector', 'http'):
                for owner, stem in ((f'cgpui_maps-{provider}', 'wire'), ('cgpui_ui', f'maps_{provider}/wire'),
                                    ('cgpui_maps', f'MAPS_{provider}/wire')):
                    extra = f'obj/{owner}/ba2293a5/__ws/src/{stem}.obj'
                    with self.subTest(name=name, extra=extra), self.assertRaisesRegex(ValueError, name):
                        check_graph(graph.replace(edge, f'{edge} {extra}'))
            for dll in ('WINHTTP.dll', 'libcurl.dll'):
                with self.subTest(name=name, dll=dll), self.assertRaisesRegex(ValueError, name):
                    check_imports(rows | {name: dict(pe=dict(direct_imports=[dll]))})

    def test_unsupported_edges_and_wrong_ownership(self):
        graph = fixture()
        for target, extra in [('empty', 'obj/cgpui_media/a.obj'), ('empty', 'obj/cgpui_devtools/a.obj'),
                              ('charts', 'obj/cgpui_maps/a.obj'), ('studio', 'obj/cgpui_example-dates/a.obj'),
                              ('media', 'obj/cgpui_media/../other/a.obj'), ('empty', 'pdfium.dll')]:
            edge = f'lab_{target}.exe : cxx_link'
            with self.subTest(extra=extra), self.assertRaisesRegex(ValueError, f'lab_{target}'):
                check_graph(graph.replace(edge, f'{edge} {extra}'))
        for invalid in (graph + graph, graph.replace('lab_pdf.exe', 'unrelated.exe'),
                        graph.replace('obj/cgpui_pdfium/a1/__ws/src/entry.obj', '', 1),
                        graph.replace(': cxx_link', ': new_link', 1)):
            with self.assertRaises(ValueError):
                check_graph(invalid)

    def test_link_library_leaks_even_without_pe_imports(self):
        graph = fixture()
        override = '  ldflags = ' + libraries(BASE + ['gdi32'])
        for invalid in (graph.replace(override, '', 1), graph.replace('  ldflags =', '  ldflags = xaudio2.lib', 1),
                        graph.replace('  c_ldflags =', '  unit_ldflags =', 1),
                        graph.replace('  ldflags =', '  ldflags = winhttp.lib', 1),
                        graph.replace('ldflags   =', 'ldflags   = pdfium.lib'),
                        graph.replace('$ld /nologo', '$ld foo.lib /nologo')):
            with self.assertRaises(ValueError):
                check_graph(invalid)

    def test_require_one_release_and_correct_output_paths(self):
        with TemporaryDirectory() as folder:
            root = Path(folder).resolve() / 'target'
            out = root / 'release'
            artifacts = []
            graph = fixture()
            for line in graph.splitlines():
                if line.startswith('build '):
                    path = out / line.split()[1]
                    path.parent.mkdir(parents=True)
                    path.write_bytes(b'placeholder')
                    artifacts.append(dict(name=path.stem, path=str(path), kind='bin'))
            (out / 'build.ninja').write_bytes(graph.encode())
            config = dict(profile='release', outputDir=str(out), triple='x86_64-pc-windows-msvc',
                          fingerprint='fixture')
            data = dict(configuration=config, status='ok', artifacts=artifacts)
            directory, metadata = inspect_build('1.0', data, root)
            self.assertEqual(directory, out / 'bin')
            self.assertEqual(metadata['graph_sha256'], sha256(graph.encode()).hexdigest())
            self.assertIn('mfplat.lib', metadata['link_libraries']['lab_studio'])
            for change in [dict(profile='dev'), dict(triple='x86_64-pc-windows-gnu')]:
                with self.assertRaises(ValueError):
                    inspect_build('1.0', dict(data, configuration=config | change), root)
            for stale in (root / 'old', out / 'bin' / 'wrong-package'):
                stale.mkdir()
                path = stale / 'lab_empty.exe'
                path.write_bytes(b'stale')
                wrong = deepcopy(data)
                wrong['artifacts'][0]['path'] = str(path)
                with self.assertRaises(ValueError):
                    inspect_build('1.0', wrong, root)


if __name__ == '__main__':
    unittest.main()
