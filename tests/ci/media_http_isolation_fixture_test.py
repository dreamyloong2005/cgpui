"""Synthetic B4 controls: the default desktop consumers must not pull in range HTTP."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import check_media_macos
from media_macho_fixture_test import CONTROLS, EXTRA, FRAMEWORKS, MEDIA, OUTPUT, STUDIO, macho
from size_tools import studio_links, svg_elf_graph, svg_elf_link
from studio_elf_media_test import component_inputs
from studio_links_test import fixture


OPTIONAL = ('byte_range/fetch', 'range_avi/index', 'range_wave/open', 'range_mjpeg/open', 'http_range/grant',
            'http_wave/open_http_wave', 'http_avi/open_http_avi', 'http_mjpeg/open_http_mjpeg')
ORDINARY = ('avi/open', 'range_mjpeg_other/open', 'http_range_other/grant', 'other/win32')
CONSUMERS = ('lab_empty', 'lab_media', 'lab_studio')


def media_path(name):
    # Use a package already present in the graph: owner checks alone cannot catch this.
    owner = 'cgpui_ui' if name == 'lab_empty' else 'cgpui_media'
    return f'obj/{owner}/0123abcd/__ws/src/media/'


class MediaHttpIsolationTests(unittest.TestCase):
    def test_pe_rejects_optional_objects_in_approved_packages(self):
        graph = fixture()
        for name in CONSUMERS:
            edge = f'{name}.exe : cxx_link'
            self.assertEqual(graph.count(edge), 1)
            base = media_path(name)
            other = ' '.join(base + stem + '.obj' for stem in ORDINARY)
            studio_links.check_graph(graph.replace(edge, f'{edge} {other}'))
            for stem in (*OPTIONAL, 'http_range/win32'):
                with self.subTest(name=name, stem=stem), self.assertRaises(ValueError):
                    studio_links.check_graph(graph.replace(edge, f'{edge} {base}{stem}.obj'))

    def test_pe_rejects_transport_dlls_even_without_explicit_link_flags(self):
        names, _ = studio_links.check_graph(fixture())
        rows = {name: dict(pe=dict(direct_imports=['KERNEL32.dll', 'libcurly.dll'])) for name in names}
        studio_links.check_imports(rows)
        for name in names:
            for dll in ('WinHTTP.DLL', 'libcurl.dll', 'LIBCURL-4.dll', 'libcurl-x64.dll'):
                with self.subTest(name=name, dll=dll), self.assertRaises(ValueError):
                    studio_links.check_imports(rows | {name: dict(pe=dict(direct_imports=[dll]))})

    def test_elf_rejects_optional_objects_in_approved_packages(self):
        for name in CONSUMERS:
            paths = component_inputs(name)
            base = media_path(name)
            svg_elf_graph.objects(name, paths + [base + stem + '.o' for stem in ORDINARY])
            for stem in (*OPTIONAL, 'http_range/curl'):
                with self.subTest(name=name, stem=stem), self.assertRaises(ValueError):
                    svg_elf_graph.objects(name, paths + [base + stem + '.o'])

    def test_elf_checks_needed_not_search_paths(self):
        tags = ('0x1 (NEEDED) Shared library: [libcurly.so.4]\n'
                '0x1d (RUNPATH) Library runpath: [/tmp/libcurl.so.4]\n')
        self.assertEqual(svg_elf_link.dynamic(tags),
                         [['NEEDED', 'libcurly.so.4'], ['RUNPATH', '/tmp/libcurl.so.4']])
        for library in ('libcurl.so', 'libcurl.so.4', 'libcurl-gnutls.so.4.8.0'):
            with self.subTest(library=library), self.assertRaises(ValueError):
                svg_elf_link.dynamic(tags + f'0x1 (NEEDED) Shared library: [{library}]\n')

    def test_macho_checks_dylibs_and_imports_not_arbitrary_strings(self):
        for name in (*CONTROLS, STUDIO, MEDIA):
            symbols = OUTPUT + EXTRA if name == MEDIA else OUTPUT if name == STUDIO else ()
            frameworks = FRAMEWORKS if symbols else ()
            path = Path(name)
            control = macho((*symbols, ('_curly_open', 1)), (*frameworks, '/usr/lib/libcurly.dylib'),
                            tail=b'_curl_easy_init\0/usr/lib/libcurl.4.dylib\0')
            check_media_macos.audit(name, path, control)
            for library in ('/usr/lib/libcurl.4.dylib', '@rpath/libcurl.dylib'):
                with self.subTest(name=name, library=library), self.assertRaises(ValueError):
                    check_media_macos.audit(name, path, macho(symbols, (*frameworks, library)))
            for symbol in ('_curl_easy_init', '_curl_multi_cleanup'):
                with self.subTest(name=name, symbol=symbol), self.assertRaises(ValueError):
                    check_media_macos.audit(name, path, macho((*symbols, (symbol, 1)), frameworks))


if __name__ == '__main__':
    unittest.main()
