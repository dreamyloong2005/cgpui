"""Exercise both symbol-link modes without starting a compiler, linker or application."""
from hashlib import sha256
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from studio_msvc_link_test import MAP
from studio_pe_test import image
import studio_msvc_pdb as cli
from size_tools import studio_msvc_link as link, studio_msvc_lines as lines
from size_tools.studio_links import Link
from size_tools.studio_msvc_files import digest, write
from size_tools.svg_targets import targets


class DebugLinkTests(unittest.TestCase):
    def setUp(self):
        self.base = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.original = self.base / 'build/full'
        self.debug = self.base / 'build/debug'
        self.temp = self.base / 'build/output'
        self.target = self.debug / 'bin'
        self.tool = self.base / 'llvm-symbolizer.exe'
        self.original.mkdir(parents=True)
        write(self.tool, b'tool')
        write(self.debug / 'source/test.cpp', b'file')
        self.enterContext(patch('builtins.print'))
        self.enterContext(patch.object(cli.common, 'ROOT', self.base))
        self.enterContext(patch.object(cli.common, 'os', SimpleNamespace(name='nt', getenv=lambda _: None)))
        self.enterContext(patch.object(cli.common.studio_maps, 'preflight', return_value='link.exe'))
        self.enterContext(patch.object(cli.common.shutil, 'which', return_value=str(self.tool)))
        self.enterContext(patch.object(cli.common, 'check_objects', return_value=dict(objects_with_lines=1)))
        self.link = self.enterContext(patch.object(link, 'timed_link', side_effect=self.replay))
        self.lines = self.enterContext(patch.object(lines, 'lookup', side_effect=self.lookup))
        self.links = self.enterContext(patch.object(link.studio_msvc_symbols, 'lookup'))
        pe = dict(direct_imports=['user32.dll'], sections=[dict(name='.text', file_bytes=512)],
                  other_file_bytes=len(image(1)) - 512)
        self.enterContext(patch.object(link.windows, 'inspect', return_value=pe))
        self.matched = cli.common.pair.Pair(self.target, {}, {}, {}, dict(build=dict(programs={})), {})
        for name, owner in targets(True)[1].items():
            exe = self.target / 'bin' / owner / (name + '.exe')
            write(exe, image(1))
            self.matched.lines['build']['programs'][name] = digest(exe)
            self.matched.edges[name] = Link(['obj/app/b.obj'], ['user32.lib'], {})
            self.matched.images[name] = dict(pe=pe, exe_bytes=len(image(1)), exe_zip_bytes=10,
                                             normalized_zip_bytes=9, normalized_pe_sha256='x')
        self.enterContext(patch.object(cli.common.pair, 'match', return_value=self.matched))
        self.end = self.enterContext(patch.object(cli.common.pair, 'unchanged'))

    def replay(self, args, target, log):
        self.assertEqual(target, self.target)
        self.assertEqual(args[3], '/MAP')
        self.assertEqual(args[-1], 'user32.lib')
        path = Path(args[2].removeprefix('/OUT:'))
        write(log, b'')
        write(path, image(2))
        write(path.with_suffix('.map'), MAP)
        options = args[4:-2]
        if log.parent.name == 'pdb':
            pdb = self.temp / 'symbols' / path.with_suffix('.pdb').name
            self.assertEqual(options, [*link.FLAGS['pdb'], '/PDB:' + str(pdb)])
            write(pdb, path.stem.encode())
        else:
            self.assertEqual(options, [])
        return dict(wall_ns=100)

    def lookup(self, tool, exe, data, mapping, pdb, source):
        self.assertEqual((tool, source, data, mapping), (self.tool, self.debug / 'source', image(2), MAP))
        self.assertNotEqual(exe.parent, pdb.parent)
        self.assertFalse(exe.with_suffix('.pdb').exists())
        self.assertNotEqual(pdb.parent, self.temp / 'symbols')
        count = 3 if exe.stem in ('lab_studio', 'lab_studio_probe') else 1
        slots = {str(i): dict(function='main', source='test.cpp', source_sha256=digest(source / 'test.cpp'))
                 for i in range(count)}
        return dict(bytes=pdb.stat().st_size, sha256=digest(pdb), locations=slots,
                    public_rvas=dict.fromkeys(slots, 'main'), source_lines=True, missing_rejected=True)

    def invoke(self):
        return cli.run(Path('full'), Path('debug'), Path('output'), 'prior', 'rebuild')

    def test_publish_only_after_all_14_pairs_and_18_line_probes(self):
        stamp = self.invoke()
        path = self.temp / 'source-lines.json'
        self.assertEqual(stamp, digest(path))
        report = json.loads(path.read_bytes())
        self.assertFalse(report['release_accepted'])
        self.assertEqual(report['profiles_sha256'], 'prior')
        self.assertEqual(report['verified_sha256'], 'rebuild')
        self.assertEqual(len(report['deltas']), 14)
        self.assertEqual(report['deltas']['lab_studio']['external_pdb']['normalized_zip_bytes'], 0)
        self.assertEqual(sum(len(v['pdb']['pdb']['locations']) for v in report['programs'].values()), 18)
        self.assertEqual(self.link.call_count, 28)
        self.assertEqual(self.lines.call_count, 14)
        self.links.assert_not_called()
        self.assertFalse(list((self.temp / 'pdb').glob('*.pdb')))
        self.end.assert_called_once()

    def test_post_link_drift_rejects_publication(self):
        self.end.side_effect = lambda *a: (self.temp / 'symbols/lab_studio.pdb').write_bytes(b'changed')
        with self.assertRaisesRegex(ValueError, 'Changed external symbols'):
            self.invoke()
        self.assertFalse((self.temp / 'source-lines.json').exists())

    def test_name_only_resolution_is_never_enough(self):
        def wrong(*args):
            return dict(self.lookup(*args), source_lines=False)
        self.lines.side_effect = wrong
        with self.assertRaisesRegex(ValueError, 'source-line coverage'):
            self.invoke()
        self.assertFalse((self.temp / 'source-lines.json').exists())

    def test_missing_or_changed_program_stops_the_trial(self):
        self.matched.lines['build']['programs']['lab_bitmap_window'] = sha256(b'changed').hexdigest()
        with self.assertRaisesRegex(ValueError, 'Changed CodeView executable'):
            self.invoke()
        self.end.assert_not_called()

    def test_unmatched_imports_do_not_count_as_symbol_size(self):
        self.matched.images['lab_empty']['pe']['direct_imports'] = ['other.dll']
        before = self.matched.images['lab_empty']
        after = dict(before, pe=dict(before['pe'], direct_imports=['user32.dll']))
        with self.assertRaisesRegex(ValueError, 'Unmatched imports'):
            cli.links.difference(before, after)


if __name__ == '__main__':
    unittest.main()
