"""B4: compare existing reports without building or launching a consumer."""
import ast
from contextlib import redirect_stderr, redirect_stdout
from copy import deepcopy
from io import StringIO
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

CI = Path(__file__).resolve().parents[2] / 'scripts' / 'ci'
sys.path.insert(0, str(CI))
import size_compare
from size_tools.compare import compare
from size_tools.consumers import CONSUMERS


def entry(size):
    return dict(exe_bytes=size, staged_bytes=size, zip_bytes=size // 2,
                pe=dict(sections=[dict(name='.text', file_bytes=size - 512)],
                        other_file_bytes=512, direct_imports=['a.dll']))


def fixture():
    return dict(schema=1, run_id='old',
                build=dict(profile='release', triple='x86_64-pc-windows-msvc', fingerprint='abc',
                           compiler='cl', compiler_version='19', mcpp='1', packages=['lab'],
                           lab_main_flags=['/MT', '/O2']),
                package=dict(format='zip', method='deflate-9', contents='exe', zlib='1'),
                consumers={name: entry(1000000) for name in CONSUMERS})


class CompareTests(unittest.TestCase):
    def setUp(self):
        self.base = fixture()
        self.current = deepcopy(self.base)
        self.current['run_id'] = 'new'

    def test_strict_threshold_and_import_details(self):
        rows = self.current['consumers']
        rows['lab_empty'] = entry(1000000 + 65536)
        rows['hello_window'] = entry(1000000 + 65537)
        rows['hello_window']['pe']['direct_imports'] = ['b.dll']
        rows['lab_button']['zip_bytes'] *= 2
        result = compare(self.base, self.current)
        self.assertEqual(result['review'], ['hello_window'])
        item = result['consumers']['hello_window']
        self.assertEqual(item['over_budget'], ['exe_bytes', 'staged_bytes'])
        self.assertEqual(item['pe']['section_delta_bytes'], {'.text': 65537})
        self.assertEqual(item['pe']['added_imports'], ['b.dll'])
        self.assertEqual(item['pe']['removed_imports'], ['a.dll'])

    def test_larger_limit_is_two_percent_of_each_baseline(self):
        self.base['consumers']['lab_empty'] = entry(5000001)
        item = self.current['consumers']['lab_empty'] = entry(5100001)
        item['staged_bytes'] += 1
        report = compare(self.base, self.current)['consumers']['lab_empty']
        self.assertEqual(report['over_budget'], ['staged_bytes'])
        self.assertEqual(report['exe_bytes']['limit'], 100000)

    def test_incompatible_or_incomplete_reports_are_not_a_pass(self):
        for field in self.base['build']:
            with self.subTest(field=field), self.assertRaises(ValueError):
                candidate = deepcopy(self.current)
                candidate['build'][field] = 'different'
                compare(self.base, candidate)
        for mutate in (lambda r: r.update(schema=2),
                       lambda r: r['package'].update(method='store'),
                       lambda r: r['consumers'].pop('lab_empty'),
                       lambda r: r['consumers']['lab_button'].update(zip_bytes=True),
                       lambda r: r['consumers']['lab_button'].update(exe_bytes=-1),
                       lambda r: r['consumers']['lab_button'].pop('pe'),
                       lambda r: r['consumers']['lab_button']['pe'].update(other_file_bytes=1)):
            with self.assertRaises(ValueError):
                candidate = deepcopy(self.current)
                mutate(candidate)
                compare(self.base, candidate)

    def test_non_windows_size_only_and_reduction(self):
        for report in (self.base, self.current):
            report['build']['triple'] = 'x86_64-linux-gnu'
            for row in report['consumers'].values():
                del row['pe']
        self.current['consumers']['component_lab']['exe_bytes'] -= 1000
        result = compare(self.base, self.current)
        self.assertFalse(result['review'])
        item = result['consumers']['component_lab']
        self.assertNotIn('pe', item)
        self.assertEqual(item['exe_bytes']['delta'], -1000)

    def test_cli_does_not_update_baseline(self):
        with TemporaryDirectory() as folder:
            old, new = (Path(folder) / name for name in ('a.json', 'b.json'))
            data = json.dumps(self.base)
            old.write_text(data, encoding='utf-8')
            for expected in (2, 0, 1):
                if expected == 1:
                    self.current['consumers']['lab_empty'] = entry(2000000)
                if expected != 2:
                    new.write_text(json.dumps(self.current), encoding='utf-8')
                with redirect_stdout(StringIO()) as out, redirect_stderr(StringIO()):
                    self.assertEqual(size_compare.main([str(old), str(new)]), expected)
                if expected != 2:
                    self.assertEqual(json.loads(out.getvalue())['baseline'], 'old')
                self.assertEqual(old.read_text(encoding='utf-8'), data)

    def test_comparison_does_not_depend_on_build_or_platform_tools(self):
        for path in (CI / 'size_compare.py', CI / 'size_tools' / 'compare.py'):
            tree = ast.parse(path.read_text(encoding='utf-8'))
            for node in ast.walk(tree):
                names = ([node.module] if isinstance(node, ast.ImportFrom)
                         else [n.name for n in node.names] if isinstance(node, ast.Import) else [])
                for name in names:
                    self.assertNotIn(name.split('.')[-1], {'subprocess', 'build', 'windows', 'measure'})


if __name__ == '__main__':
    unittest.main()
