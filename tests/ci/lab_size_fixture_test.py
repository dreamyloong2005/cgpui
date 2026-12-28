"""B4 report validation stays portable and never launches the consumers."""
import ast
from copy import deepcopy
from pathlib import Path
import sys
import unittest

CI = Path(__file__).resolve().parents[2] / 'scripts' / 'ci'
sys.path.insert(0, str(CI))
from size_compare_test import fixture
from studio_pe_test import OPTIONAL, change, image
from studio_image_codec_inputs import LEAF, RENDERER
from size_tools import lab_policy, studio_pe
from size_tools.compare import compare
from size_tools.consumers import CONSUMERS
from size_tools.studio_links import SYSTEM_LIBS


def inventory(maps=True):
    r = fixture()
    r.update(schema=2, policy=lab_policy.policy())
    r['build'].update(packages=['examples/component_lab', 'examples/hello_window', 'examples/workbench'],
                      lab_main_flags=['/std:c++latest', '/MT', '/O2', '/DNDEBUG'])
    links = r['links'] = dict(graph_sha256='f' * 64, owners={}, libraries={}, maps={})
    for name, row in r['consumers'].items():
        row.update(exe_sha256='a' * 64, zip_sha256='b' * 64)
        row['pe']['direct_imports'] = ['user32.dll']
        links['owners'][name] = dict.fromkeys(lab_policy.expected_owners(name), 2)
        links['libraries'][name] = sorted(lib + '.lib' for lib in SYSTEM_LIBS)
        if maps:
            examples = {}
            if lab_policy.PACKAGES[name] == 'component-lab':
                examples = {'cgpui_component-lab/' + k + '.obj': int(name == wanted)
                            for k, wanted in (('button_scene', 'lab_button'), ('progress', 'component_lab'),
                                              ('effect_file', 'lab_effect'))}
            links['maps'][name] = dict(filename=name + '.map', map_sha256='c' * 64,
                normalized_pe_sha256='d' * 64, symbols=dict(function_rows=4,
                    distinct_function_addresses=3, function_rows_by_owner={'cgpui_ui': 2},
                    other_function_rows=1, ambiguous_object_rows={'window.obj': 1}, example_object_rows=examples))
    return r


class ReleaseIdentityTests(unittest.TestCase):
    def test_pe_signing_policy_is_checked_not_assumed(self):
        data = image(123)
        studio_pe.require_no_certificate(data)
        directory = OPTIONAL + 112 + 4 * 8
        for bad in (change(data, directory, 1024), change(data, directory + 4, 256),
                    change(data, OPTIONAL + 108, 20), data[:128]):
            with self.assertRaises(ValueError):
                studio_pe.require_no_certificate(bad)

    def test_changes_in_evidence_are_not_changes_in_policy(self):
        for maps in (False, True):
            old, new = inventory(maps), inventory(maps)
            new['links']['graph_sha256'] = '3' * 64
            new['links']['owners']['hello_window']['cgpui_ui'] += 1
            if maps:
                symbols = new['links']['maps']['hello_window']['symbols']
                symbols['function_rows_by_owner']['cgpui_ui'] += 2
                symbols['function_rows'] += 2
            diff = compare(old, new)
            self.assertEqual(diff['schema'], 2)
            self.assertEqual(diff['review'], [])
            row = diff['consumers']['hello_window']
            self.assertEqual(row['object_delta'], {'cgpui_ui': 1})
            self.assertEqual(row.get('function_row_delta'), {'cgpui_ui': 2} if maps else None)

    def test_codec_extraction_is_a_measured_delta_not_a_policy_change(self):
        old, new = inventory(), inventory()
        for name in CONSUMERS:
            old['links']['owners'][name][RENDERER] += 2
            new['links']['owners'][name][LEAF] = 2
        for row in compare(old, new)['consumers'].values():
            self.assertEqual(row['object_delta'], {RENDERER: -2, LEAF: 2})
        for count in (None, 0, 1, 3):
            bad = deepcopy(new)
            owners = bad['links']['owners']['lab_empty']
            if count is None:
                del owners[LEAF]
            else:
                owners[LEAF] = count
            with self.subTest(count=count), self.assertRaisesRegex(ValueError, 'codec'):
                compare(bad, deepcopy(bad))

    def test_invalid_even_when_both_reports_agree(self):
        for mutate in (
            lambda r: r['policy']['features'].pop('lab_empty'),
            lambda r: r['policy'].update(linked_backends=['vulkan']),
            lambda r: r['policy'].update(signing='unverified'),
            lambda r: r['build']['lab_main_flags'].append('/MD'),
            lambda r: r['links']['owners']['lab_empty'].pop('cgpui_renderer-vulkan'),
            lambda r: r['links']['owners']['hello_window'].update(cgpui_markdown=1),
            lambda r: r['links']['owners']['lab_empty'].update(cgpui_app=True),
            lambda r: r['links']['libraries']['lab_button'].append('mfplat.lib'),
            lambda r: r['links']['maps'].pop('hello_window'),
            lambda r: r['links']['maps']['component_lab'].update(map_sha256=''),
            lambda r: r['links']['maps']['lab_button'].update(filename='lab_empty.map'),
            lambda r: r['links']['maps']['lab_empty']['symbols'].update(other_function_rows=0),
            lambda r: r['links']['maps']['lab_empty']['symbols']['example_object_rows'].update(
                {'cgpui_component-lab/progress.obj': 1}),
            lambda r: r['links']['maps']['component_lab']['symbols']['example_object_rows'].clear(),
            lambda r: r['consumers']['lab_empty']['pe'].update(direct_imports=['MFPlat.dll']),
            lambda r: r['consumers']['lab_button'].update(staged_bytes=1),
            lambda r: r.update(schema=1),
        ):
            bad = inventory()
            mutate(bad)
            with self.subTest(mutate=mutate), self.assertRaises(ValueError):
                compare(bad, deepcopy(bad))

    def test_no_mixing_historical_reports_or_optional_maps(self):
        for other in (fixture(), inventory(False)):
            with self.assertRaises(ValueError):
                compare(inventory(), other)
        self.assertEqual(compare(fixture(), fixture())['schema'], 1)

    def test_new_direct_dependency_requires_review(self):
        new = inventory()
        new['consumers']['lab_button']['pe']['direct_imports'].append('version.dll')
        self.assertEqual(compare(inventory(), new)['review'], ['lab_button'])

    def test_module_boundaries(self):
        folder = CI / 'size_tools'
        for path in (folder / 'lab_policy.py', folder / 'lab_evidence.py', folder / 'compare.py'):
            text = path.read_text(encoding='utf8')
            self.assertLessEqual(len(text.splitlines()), 130)
            imports = [n.module for n in ast.walk(ast.parse(text)) if isinstance(n, ast.ImportFrom)]
            self.assertFalse(set(imports) & {'build', 'windows', 'lab_links', 'studio_maps'})
            self.assertNotIn('subprocess', text)
        cli = (CI / 'size_report.py').read_text(encoding='utf8')
        self.assertIn('lab_links.inspect', cli)
        self.assertNotIn('build.ninja', cli)
        self.assertNotIn('unpack_from', cli)


if __name__ == '__main__':
    unittest.main()
