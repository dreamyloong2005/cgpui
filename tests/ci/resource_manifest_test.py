"""B3 application resource declarations. Uses only an isolated staging directory."""
from contextlib import redirect_stderr, redirect_stdout
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
import stat
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import resource_manifest
from resource_tools.files import ordinary
from resource_tools.manifest import make_manifest


def row(path='tile.png', **changes):
    base = dict(path=path, component='maps', platform='any', backend='any', required=True,
                license='Test fixture: CC0-1.0', redistributable=True, load='bundled')
    return {**base, **changes}


class Resources(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        (self.root / 'tile.png').write_bytes(b'xyz')
        self.spec = self.root / 'spec.json'

    def manifest(self, *rows, platform='windows', backend='dx12', **kwargs):
        return make_manifest(dict(schema=1, resources=list(rows)), self.root, platform, backend, **kwargs)

    def cli(self, *args):
        with redirect_stdout(StringIO()) as out, redirect_stderr(StringIO()) as err:
            status = resource_manifest.main(['--spec', str(self.spec), '--root', str(self.root),
                                             '--platform', 'windows', '--backend', 'dx12', *args])
        return status, out.getvalue(), err.getvalue()

    def test_explicit_files_sorted_without_scanning_or_content_double_count(self):
        (self.root / 'unrelated.data').write_bytes(b'ignored')
        second = row('资源/a.png', source='tile.png', component='docs', load='external', fallback='placeholder')
        with patch.object(Path, 'rglob', side_effect=AssertionError('scanning is not allowed')):
            result = self.manifest(second, row())
        self.assertEqual(result, self.manifest(row(), second))
        self.assertEqual(result['mode'], 'package')
        first, duplicate = result['resources']
        self.assertEqual(first, dict(row(), status='present', size=3, sha256=sha256(b'xyz').hexdigest()))
        self.assertNotIn('source', duplicate)
        totals = result['totals']
        self.assertEqual(totals['present_bytes'], 6)
        self.assertEqual(totals['complete_bytes'], 6)
        self.assertEqual(totals['distinct_present_bytes'], 3)
        self.assertEqual(totals['bundled_bytes'], 3)
        self.assertEqual(totals['present_bytes_by_component'], {'maps': 3, 'docs': 3})
        self.assertEqual(totals['present_bytes_by_load']['external'], 3)

    def test_optional_absence_and_future_download_do_not_claim_an_observed_hash(self):
        remote = row('extra.pdf', load='on-demand', required=False, fallback='disable preview')
        result = self.manifest(remote)
        self.assertIsNone(result['totals']['complete_bytes'])
        self.assertEqual(result['totals']['missing_optional'], 1)
        self.assertEqual(result['resources'][0]['status'], 'missing-optional')
        pin = dict(size=100, sha256='a' * 64)
        result = self.manifest({**remote, **pin}, row())
        first = result['resources'][0]
        self.assertEqual(first['expected'], pin)
        self.assertIsNone(first['size'])
        self.assertIsNone(first['sha256'])
        self.assertEqual(result['totals']['complete_bytes'], 103)
        self.assertEqual(result['totals']['present_bytes'], 3)
        for inventory in (True, False):
            with self.assertRaisesRegex(ValueError, 'Missing required'):
                self.manifest(dict(remote, required=True, **pin), inventory=inventory)

    def test_pins_require_exact_local_bytes(self):
        match = row(size=3, sha256=sha256(b'xyz').hexdigest())
        self.assertEqual(self.manifest(match)['totals']['present_bytes'], 3)
        for item in (row(size=3), row(sha256='b' * 64), dict(match, size=False),
                     dict(match, size=4), dict(match, sha256='f' * 64), dict(match, sha256='not-a-hash')):
            with self.subTest(item=item), self.assertRaises(ValueError):
                self.manifest(item)

    def test_redistribution_requires_explicit_approval_even_for_optional_files(self):
        item = row(redistributable=False)
        with self.assertRaisesRegex(ValueError, 'redistribution'):
            self.manifest(item)
        with self.assertRaisesRegex(ValueError, 'redistribution'):
            self.manifest(dict(item, path='absent', required=False, fallback='omit'))
        result = self.manifest(item, inventory=True)
        self.assertEqual(result['mode'], 'inventory')
        self.assertIs(result['resources'][0]['redistributable'], False)

    def test_target_and_schema_fail_closed(self):
        for item in (row(platform='linux'), row(backend='vulkan'), row(license='  '), row(component=''),
                     row(required=1), row(redistributable='true'), row(load='unknown'), row(extra=True),
                     row(required=False), row(load='document'), row(load='external', fallback='  '),
                     {k: v for k, v in row().items() if k != 'redistributable'}):
            with self.subTest(item=item), self.assertRaises(ValueError):
                self.manifest(item, inventory=True)
        for value in ({}, {'schema': 1, 'resources': {}}, {'schema': True, 'resources': []}):
            with self.assertRaises(ValueError):
                make_manifest(value, self.root, 'linux', 'vulkan')
        with self.assertRaises(ValueError):
            self.manifest(row(), platform='linux', backend='dx12')
        self.manifest(row(), platform='linux', backend='vulkan')
        self.manifest(row(platform='macos'), platform='macos', backend='metal')

    def test_no_traversal_absolute_or_windows_aliases_in_either_path(self):
        for name in ('', '.', '..', '../a', 'x/../y', 'x//y', 'x/./y', 'x/', 'C:/x', '//share/path',
                     '/root', 'x\\a', 'x:stream', 'x\0name', 'COM1.txt', 'LPT²', 'con', 'con .txt',
                     'nested/NUL.pdf', 'dir./name', 'name ', 'file*', None):
            for field in ('path', 'source'):
                with self.subTest(name=name, field=field), self.assertRaises(ValueError):
                    self.manifest(row(required=False, fallback='omit', **{field: name}))

    def test_conflicts_include_absent_files_and_ancestor_file_paths(self):
        for a, b in [('x', 'x'), ('A', 'a'), ('é', 'e\u0301'), ('assets/x', 'ASSETS'), ('B/C', 'b/c/d')]:
            with self.subTest(paths=(a, b)), self.assertRaisesRegex(ValueError, 'Conflicting'):
                self.manifest(row(a, required=False, fallback='skip'), row(b, source='tile.png'))

    def test_directory_and_non_directory_ancestor_are_not_optional_absences(self):
        (self.root / 'folder').mkdir()
        for src in ('folder', 'tile.png/x'):
            with self.assertRaises(ValueError):
                self.manifest(row(source=src, required=False, fallback='omit'))

    def test_symlink_and_dangling_symlink_are_not_optional_absences(self):
        try:
            (self.root / 'link').symlink_to(self.root / 'tile.png')
            (self.root / 'dangling').symlink_to(self.root / 'absent')
            (self.root / 'jump').symlink_to(self.root, target_is_directory=True)
        except OSError as exc:
            self.skipTest(f'Host cannot create symlinks: {exc}')
        for src in ('link', 'jump/tile.png', 'dangling', 'jump/absent'):
            with self.assertRaisesRegex(ValueError, 'Link'):
                self.manifest(row(source=src, required=False, fallback='omit'))
        with self.assertRaisesRegex(ValueError, 'Link'):
            make_manifest(dict(schema=1, resources=[]), self.root / 'jump', 'windows', 'vulkan')

    def test_reparse_points_rejected_even_when_the_host_cannot_create_them(self):
        with patch.object(Path, 'lstat') as inspect:
            inspect.return_value.st_mode = stat.S_IFDIR
            inspect.return_value.st_file_attributes = stat.FILE_ATTRIBUTE_REPARSE_POINT
            with self.assertRaisesRegex(ValueError, 'reparse'):
                ordinary(self.root)

    def test_cli_inventory_and_exclusive_output(self):
        self.spec.write_text(json.dumps(dict(schema=1, resources=[row(redistributable=False)])), 'utf-8-sig')
        output = self.root / 'report.json'
        command = ('--output', str(output))
        self.assertEqual(self.cli(*command)[0], 2)
        self.assertFalse(output.exists())
        self.assertEqual(self.cli('--inventory', *command)[0], 0)
        original = output.read_bytes()
        self.assertEqual(json.loads(original)['mode'], 'inventory')
        self.assertEqual(self.cli('--inventory', *command)[0], 2)
        self.assertEqual(output.read_bytes(), original)
        self.assertEqual(json.loads(self.cli('--inventory')[1]), json.loads(original))

    def test_cli_disallows_duplicate_fields_and_writing_a_missing_input(self):
        self.spec.write_text('{"schema":1,"resources":[],"resources":[]}', 'utf-8')
        code, out, err = self.cli()
        self.assertEqual((code, out), (2, ''))
        self.assertIn('Duplicate', err)
        item = row('missing', required=False, fallback='omit')
        self.spec.write_text(json.dumps(dict(schema=1, resources=[item])), 'utf-8')
        dest = self.root / 'missing'
        self.assertEqual(self.cli('--output', str(dest))[0], 2)
        self.assertFalse(dest.exists())


if __name__ == '__main__':
    unittest.main()
