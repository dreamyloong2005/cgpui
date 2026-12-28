"""Synthetic, host-independent checks of the ELF factorial experiment."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_elf_media_test import component_inputs
from studio_image_codec_inputs import codec_inputs

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import svg_linux
from size_tools.svg_elf_build import commands
from size_tools.svg_elf_graph import LIBS, OWNERS, link_flags, objects, owners, parse
from size_tools.svg_elf_link import dynamic, pulled, relink
from size_tools.studio_links import NAMES
from size_tools.studio_svg import HANDLERS


def fixture():
    common = [f'obj/{name}/a1234567/basic.o' for name in sorted(OWNERS)
              if name != 'cgpui_tests-svg-windows' and not name.startswith('vendor')]
    common.extend(f'obj/vendor_lunasvg/00000000/luna{i}.o' for i in range(10))
    common.extend(f'obj/vendor_plutovg/00000000/pluto{i}.o' for i in range(11))
    common.extend(f'obj/cgpui_renderer/aaaaaaaa/{h}.o' for h in sorted(HANDLERS))
    common.extend(codec_inputs('o'))
    lines = ['rule cxx_link',
             '  command = $cxx @$out.rsp -o $out $ldflags $unit_ldflags -Wl,--dependency-file=$out.d',
             '  rspfile = $out.rsp', '  rspfile_content = $in_newline']
    for name, entry in [('bitmap', 'bitmap'), ('svg', 'vector')]:
        own = [f'obj/cgpui_tests-svg-windows/01234567/{stem}.o' for stem in (entry, 'window', 'trace')]
        lines.extend([f'build bin/tests-svg-windows/lab_{name}_window : cxx_link ' + ' '.join(own + common),
                      '  ldflags = --sysroot=/ -Wl,--sysroot=/ -Wl,--dynamic-linker=/lib64/ld-linux-x86-64.so.2 '
                      '-L/usr/lib64 -Wl,-rpath,/usr/lib64 -specs=/out/mcpp-clean-link.specs -L/sdk/lib '
                      + ' '.join('-l' + lib for lib in sorted(LIBS)),
                      '  unit_ldflags = -static-libstdc++ -Wl,--disable-new-dtags'])
    return '\n'.join(lines)


class ElfTests(unittest.TestCase):
    def test_media_uses_runtime_loaders_not_direct_audio_links(self):
        lines = fixture().splitlines()
        local = dict(line.strip().split(' = ', 1) for line in lines[-2:])
        for name in ('lab_studio', 'lab_studio_probe', 'lab_media'):
            base = local['ldflags'] + ('' if name == 'lab_media' else ' -lxcb-randr')
            for extra in ('', ' -ldl -lpulse', ' -ldl -lsndfile'):
                with self.subTest(name=name, extra=extra), self.assertRaisesRegex(ValueError, 'libraries'):
                    link_flags(dict(local, ldflags=base + extra), '/out', '/sdk', 'release', name)
            flags = link_flags(dict(local, ldflags=base + ' -ldl'), '/out', '/sdk', 'release', name)
            self.assertIn('-ldl', flags)

    def test_optional_map_sources_are_opt_in_even_when_mispackaged(self):
        self.assertEqual(len(NAMES), 11)
        self.assertFalse({'lab_maps_vector', 'lab_maps_http'}.intersection(NAMES))
        for name in (*NAMES, 'lab_studio_probe'):
            allowed = owners(name)
            paths = component_inputs(name)
            self.assertFalse({'cgpui_maps-vector', 'cgpui_maps-http'} & objects(name, paths).keys())
            for provider in ('vector', 'http'):
                for owner in {f'cgpui_maps-{provider}', 'cgpui_ui'} | ({'cgpui_maps'} & allowed):
                    extra = f'obj/{owner}/ba2293a5/__ws/src/maps_{provider}/wire.o'
                    with self.subTest(name=name, extra=extra), self.assertRaisesRegex(ValueError, name):
                        objects(name, paths + [extra])

    def test_map_archive_is_not_a_studio_dependency(self):
        archive = 'cgpui_maps-archive'
        for name in ('lab_studio', 'lab_studio_probe', 'lab_maps'):
            paths = component_inputs(name)
            if name == 'lab_maps':
                with self.assertRaisesRegex(ValueError, name):
                    objects(name, paths[:-1])
            self.assertEqual(archive in objects(name, paths), name == 'lab_maps')
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, name):
                objects(name, paths + ['obj/cgpui_maps/0123abcd/__ws/src/maps/archive_index.o'])

    def test_both_links_and_profile_are_bound(self):
        graph = fixture()
        edges, flags, members, counts = parse(graph, '/out', '/sdk', 'release')
        self.assertEqual(len(edges), 2)
        self.assertEqual(counts['lab_svg_window']['cgpui_tests-svg-windows'], 3)
        self.assertEqual(len(members), 29)
        self.assertNotIn('-Wl,--gc-sections', flags['lab_svg_window'])
        for sdk, profile in [('/other', 'release'), ('/sdk', 'dev-lines')]:
            with self.assertRaises(ValueError):
                parse(graph, '/out', sdk, profile)
        for old, new in [('bitmap.o', 'vector.o'), ('window.o', '../window.o'), ('basic.o', 'different.o'),
                         ('lib64 -specs', 'lib64 -Wl,--gc-sections -specs'), ('/out/', '/other/'),
                         ('-L/sdk/lib', '@another.rsp'), ('-lvulkan', '-lvulkan -lpng'),
                         ('obj/vendor_lunasvg', 'obj/other'), ('$in_newline', '$in'),
                         ('lab_svg_window', 'lab_bitmap_window'), ('trace.o', 'trace.o | other.o')]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                parse(graph.replace(old, new, 1), '/out', '/sdk', 'release')

    def test_check_compiler_and_section_flags_on_every_object(self):
        base = Path.cwd()
        edges = {'a': ['x.o', 'obj/vendor_plutovg/y.o'], 'b': ['x.o']}
        flags = '-O2 -ffunction-sections -fdata-sections -fPIC -DNDEBUG'.split()
        database = [dict(directory=str(base), arguments=[cc, std, *flags, '-o', obj])
                    for cc, std, obj in [('/usr/bin/g++', '-std=c++23', 'x.o'),
                                         ('/usr/bin/gcc', '-std=c11', 'obj/vendor_plutovg/y.o')]]
        self.assertEqual(commands(database, base, edges, 'release')['unique_inputs']['/usr/bin/gcc'], 1)
        for db in [database[:1], database + database, [database[0], database[1] | {
                'arguments': database[1]['arguments'] + ['-O1']}]]:
            with self.assertRaises(ValueError):
                commands(db, base, edges, 'release')

    def test_check_actual_extraction_and_dynamic_tags(self):
        archive = Path('lib.a')
        members = ['lunasvg.o', 'svg_rasterization_lunasvg.o', 'graphics.o']
        data = 'lib.a\n' + ''.join(f'(lib.a){m}\n' for m in members)
        self.assertEqual(pulled(data, archive, members, True), members)
        self.assertEqual(pulled('lib.a', archive, members, False), [])
        for trace, vector in [(data, False), ('lib.a', True), ('', False), (data + '(lib.a)other.o', True)]:
            with self.assertRaises(ValueError):
                pulled(trace, archive, members, vector)
        tags = '0x1 (NEEDED) Shared library: [libc.so.6]\n0xa (RPATH) Library rpath: [/usr/lib64]'
        self.assertEqual(dynamic(tags), [['NEEDED', 'libc.so.6'], ['RPATH', '/usr/lib64']])
        for text in ['', tags[:-1], tags.replace('NEEDED', 'OTHER')]:
            with self.assertRaises(ValueError):
                dynamic(text)

    def test_refuse_nonidentical_replay_before_splitting(self):
        with TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            source = root / 'lab_svg_window'
            source.write_bytes(b'original')
            (root / 'direct').mkdir()
            (root / 'direct' / source.name).write_bytes(b'wrong')
            with (patch('size_tools.svg_elf_link.subprocess.run'), patch('size_tools.svg_elf_link.split') as split,
                  self.assertRaisesRegex(ValueError, 'relink')):
                relink(root, root, source, [], [], None, [], 'dev-lines', 'direct')
            split.assert_not_called()
            self.assertEqual(source.read_bytes(), b'original')

    def test_no_reuse_or_passing_report_after_partial_run(self):
        with TemporaryDirectory() as temp, patch.object(svg_linux, 'stage', return_value=dict(programs={})) as stage:
            folder = Path(temp).resolve() / 'run'
            with patch.object(svg_linux, 'exercise', side_effect=ValueError('capture')), self.assertRaises(ValueError):
                svg_linux.run(folder, 'release', ['x11'])
            self.assertTrue((folder / 'build.json').is_file())
            self.assertFalse((folder / 'report.json').exists())
            with self.assertRaises(ValueError):
                svg_linux.run(folder, 'release', ['x11'])
            stage.assert_called_once()


if __name__ == '__main__':
    unittest.main()
