"""Offline checks of the effective Windows desktop link flags, not global string searches."""
from pathlib import Path
import unittest

from studio_stage_test import graph
from size_tools.studio_links import check_graph, checked_edges
from size_tools.studio_ninja import link_edges
from size_tools.svg_stage import configured_edges, probe_edges

LINKER = Path(__file__).resolve().parent / 'Visual Studio' / 'link.exe'
TOOLS = ''.join(f'{k} = "{p.as_posix()}"\n' for k, p in (
    ('ld', LINKER), ('cc', LINKER.with_name('cl.exe')), ('cxx', LINKER.with_name('cl.exe'))))


def lto_graph():
    # mcpp emits the same linker mode in the inactive c_ldflags and overrides
    # the global ldflags for programs with their own dependency lists.
    return graph().replace('ldflags   =', 'ldflags   = /LTCG').replace(
        'ldflags =', 'ldflags = /LTCG')


class ProfileTests(unittest.TestCase):
    def test_pin_all_three_tools_without_overrides_or_embedded_options(self):
        raw = TOOLS + graph()
        self.assertEqual(probe_edges(raw, True, linker=LINKER), probe_edges(graph(), True))
        for row in TOOLS.splitlines():
            for replacement in ('', row + '\n' + row, '  ' + row, row + ' /GL',
                                row.replace('Visual Studio', 'elsewhere')):
                with self.subTest(row=row, replacement=replacement), self.assertRaises(ValueError):
                    probe_edges(raw.replace(row, replacement), True, linker=LINKER)
        with self.assertRaises(ValueError):
            probe_edges(raw, True, linker=Path('link.exe'))

    def test_configure_only_requires_exactly_the_ten_selected_example_edges(self):
        # mcpp configuration emits test targets instead of the empty window
        # and native probes. Never downgrade the 14-program measurement.
        lines = graph().splitlines()
        start = next(i for i, line in enumerate(lines) if 'lab_empty.exe' in line)
        dock = next(i for i, line in enumerate(lines) if 'lab_dock.exe' in line)
        end = next(i for i, line in enumerate(lines) if 'lab_bitmap_window.exe' in line)
        raw = TOOLS + '\n'.join(lines[:start] + lines[dock:end])
        result = configured_edges(raw, profile='release', linker=LINKER)
        self.assertEqual(len(result), 10)
        self.assertNotIn('lab_empty', result)
        with self.assertRaises(ValueError):
            probe_edges(raw, True, linker=LINKER)
        for bad in (raw.replace('lab_pdf.exe', 'lab_other.exe'), TOOLS + graph(),
                    raw.replace('ld = ', 'ar = '), raw.replace('  ldflags =', '  ldflags = /LTCG', 1)):
            with self.subTest(), self.assertRaises(ValueError):
                configured_edges(bad, profile='release', linker=LINKER)
        for bad in (None, Path('link.exe')):
            with self.assertRaises(ValueError):
                configured_edges(raw, profile='release', linker=bad)

    def test_profiles_preserve_the_complete_ordered_object_and_library_lists(self):
        normal = probe_edges(graph(), True)
        self.assertEqual(len(normal), 14)
        self.assertEqual(normal['lab_empty'].libraries.count('gdi32.lib'), 2)
        for profile in ('release', 'ship-size', 'ship-gw', 'ship-lto', 'ship-lines'):
            raw = lto_graph() if profile == 'ship-lto' else graph()
            with self.subTest(profile=profile):
                self.assertEqual(probe_edges(raw, True, profile=profile), normal)
                self.assertEqual(probe_edges(raw, False, profile=profile), probe_edges(graph(), False))

    def test_ltcg_cannot_leak_into_release_or_other_consumers(self):
        raw = lto_graph()
        for profile in ('release', 'ship-size', 'ship-gw', 'ship-lines'):
            with self.subTest(profile=profile), self.assertRaises(ValueError):
                probe_edges(raw, True, profile=profile)
        for check in (check_graph, checked_edges):
            with self.subTest(check=check), self.assertRaises(ValueError):
                check(raw)
        with self.assertRaises(ValueError):
            link_edges(raw, {'bin/component-lab/lab_empty.exe': 'lab_empty'})
        for profile in ('ship-lto', 'other', 'ship-base', ''):
            with self.subTest(profile=profile), self.assertRaises(ValueError):
                probe_edges(graph(), True, profile=profile)

    def test_local_bindings_override_global_per_target(self):
        normal = probe_edges(graph(), True)
        # Every target gets its own overriding binding even if it previously inherited flags.
        lines = lto_graph().splitlines()
        inherited = lines[0].split('=', 1)[1]
        for i in reversed(range(len(lines))):
            if 'lab_studio.exe' in lines[i] or 'lab_studio_probe.exe' in lines[i]:
                lines.insert(i + 1, '  ldflags =' + inherited)
        raw = '\n'.join(lines)
        self.assertEqual(probe_edges(raw, True, profile='ship-lto'), normal)
        for name in normal:
            index = next(i for i, line in enumerate(lines) if f'/{name}.exe ' in line) + 1
            self.assertIn('ldflags = /LTCG', lines[index])
            for replacement in ('', '/LTCG /LTCG', '/LTCG:OFF', '/LTCG /MAP'):
                edited = lines.copy()
                edited[index] = edited[index].replace('/LTCG', replacement)
                with self.subTest(name=name, replacement=replacement), self.assertRaises(ValueError):
                    probe_edges('\n'.join(edited), True, profile='ship-lto')

    def test_inactive_bindings_and_other_edges_cannot_substitute_for_a_linker_option(self):
        decoy = graph().replace('c_ldflags =', 'c_ldflags = /LTCG')
        decoy += '\nbuild bin/other.exe : cxx_link obj/unrelated.obj\n  ldflags = /LTCG\n'
        self.assertEqual(probe_edges(decoy, True), probe_edges(graph(), True))
        with self.assertRaises(ValueError):
            probe_edges(decoy, True, profile='ship-lto')

    def test_effective_flags_include_unit_ldflags(self):
        raw = 'unit_ldflags = /LTCG\n' + graph()
        self.assertEqual(probe_edges(raw, True, profile='ship-lto'), probe_edges(graph(), True))
        for extra in ('', '/LTCG /LTCG', '/LTCG /LTCG:OFF', '/LTCG @other.rsp', '/LTCG invalid.lib'):
            bad = raw.replace('  c_ldflags =', f'  unit_ldflags = {extra}\n  c_ldflags =', 1)
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                probe_edges(bad, True, profile='ship-lto')
        with self.assertRaises(ValueError):
            probe_edges('unit_ldflags = /LTCG\n' + lto_graph(), True, profile='ship-lto')


if __name__ == '__main__':
    unittest.main()
