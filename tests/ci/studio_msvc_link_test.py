"""Offline direct-object link replay, PE control and one-switch-at-a-time accounting."""
import gzip
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_pe_test import image

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_msvc_link as trial
from size_tools.studio_links import Link
from size_tools.studio_msvc_matrix import comparison

MAP = b""" Address Publics by Value Rva+Base Lib:Object
 0001:00000010       main   0000000140001010 f   b.obj
 Static symbols
"""


class LinkTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve() / 'a trial'
        (self.root / 'symbols').mkdir(parents=True)
        self.edge = Link(['obj/a/b.obj', 'obj/c/d.obj'], ['user32.lib', 'gdi32.lib', 'user32.lib'], {})
        self.replay = image(2)
        self.log = self.enterContext(patch.object(trial, 'timed_link', side_effect=self.link))
        self.lookup = self.enterContext(patch.object(trial.studio_msvc_symbols, 'lookup', return_value={'age': 1}))
        self.enterContext(patch.object(trial.windows, 'inspect', return_value={'direct_imports': ['user32.dll']}))

    def link(self, args, target, log):
        self.assertEqual(target, self.root)
        self.assertEqual(args[:2], ['link.exe', '/nologo'])
        self.assertEqual(args[3], '/MAP')
        self.assertEqual(args[-3:], self.edge.libraries)
        self.assertEqual(args[-4][0], '@')
        self.assertEqual(Path(args[-4][1:]).read_text('utf-8-sig').splitlines(), self.edge.objects)
        path = Path(args[2].removeprefix('/OUT:'))
        path.write_bytes(self.replay)
        path.with_suffix('.map').write_bytes(MAP)
        return dict(wall_ns=123)

    def replay_mode(self, mode):
        (self.root / mode).mkdir()
        (self.root / 'diagnostics' / mode).mkdir(parents=True)
        return trial.link(self.root, self.root, self.edge, 'link.exe', 'llvm-symbolizer.exe',
                          'lab_empty', mode, image(1))

    def test_explicit_flags_and_original_release(self):
        flags = dict(release=[], none=['/OPT:NOREF,NOICF'], ref=['/OPT:REF,NOICF'],
                     icf=['/OPT:NOREF,ICF'], both=['/OPT:REF,ICF'],
                     pdb=['/DEBUG:FULL', '/OPT:REF,ICF', '/PDBALTPATH:%_PDB%',
                          '/PDB:' + str(self.root / 'symbols/lab_empty.pdb')])
        self.assertEqual(trial.FLAGS.keys(), flags.keys())
        for mode, options in flags.items():
            row = self.replay_mode(mode)
            wanted = [] if mode == 'release' else ['/INCREMENTAL:NO', *options]
            self.assertEqual(self.log.call_args.args[0][4:-4], wanted)
            raw = (self.root / mode / 'lab_empty.exe').read_bytes()
            self.assertEqual(raw, image(1 if mode == 'release' else 2))
            self.assertEqual(row['exe_sha256'], sha256(raw).hexdigest())
            self.assertEqual(row['functions']['function_rows'], 1)
            self.assertEqual(row['map_sha256'], sha256(MAP).hexdigest())
            path = self.root / 'diagnostics' / mode / 'lab_empty.map.gz'
            self.assertEqual(gzip.decompress(path.read_bytes()), MAP)
            self.assertEqual('pdb' in row, mode == 'pdb')
        self.lookup.assert_called_once()

    def test_reject_replay_change(self):
        self.replay = self.replay[:-1] + b'x'
        with self.assertRaisesRegex(ValueError, 'outside linker timestamps'):
            self.replay_mode('release')
        self.assertFalse((self.root / 'release/lab_empty.exe').exists())

    def test_independent_and_combined_savings_are_not_additive(self):
        sizes = dict(release=50, none=100, ref=70, icf=60, both=50, pdb=55)
        rows = {k: dict(exe_bytes=n, normalized_pe_sha256=str(n)) for k, n in sizes.items()}
        self.assertEqual(comparison(rows), dict(
            ref_without_icf=30, ref_with_icf=10, icf_without_ref=40, icf_with_ref=20, combined=50,
            saving_vs_release=0, same_release_image=True, pdb_image_overhead=5))
        rows['both']['normalized_pe_sha256'] = 'different'
        self.assertFalse(comparison(rows)['same_release_image'])
        with self.assertRaises(ValueError):
            comparison(dict(rows, extra=rows['ref']))
        rows['pdb']['exe_bytes'] = False
        with self.assertRaises(ValueError):
            comparison(rows)
        del rows['pdb']
        with self.assertRaises(ValueError):
            comparison(rows)


class DiagnosticTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.runner = self.enterContext(patch.object(trial.subprocess, 'Popen'))
        self.child = self.runner.return_value.__enter__.return_value
        self.child.wait.return_value = 0
        self.enterContext(patch.object(trial, 'peaks', return_value=dict(peak_commit_bytes=1024)))

    def run_link(self, output, *flags):
        log = self.root / f'{self.runner.call_count}.log'
        def launch(*args, stdout, **kwargs):
            stdout.write(output)
            return self.runner.return_value
        self.runner.side_effect = launch
        return trial.timed_link(['link.exe', *flags], self.root, log)

    def test_only_empty_or_exact_ltcg_progress(self):
        normal = b'Generating code\r\nFinished generating code\r\n'
        self.assertEqual(self.run_link(b'')['peak_commit_bytes'], 1024)
        for data in [normal, b'', *('正在生成代码\r\n已完成代码的生成\r\n'.encode(enc)
                                     for enc in ('cp936', 'utf-8'))]:
            self.assertEqual(self.run_link(data, '/LTCG')['peak_commit_bytes'], 1024)
        for data in [normal * 2, normal[:-2], normal.splitlines(keepends=True)[0],
                     normal + b'LINK : warning LNK0000\n', b'Finished generating code\nGenerating code\n']:
            with self.subTest(data=data), self.assertRaisesRegex(ValueError, 'diagnostics'):
                self.run_link(data, '/LTCG')
        with self.assertRaisesRegex(ValueError, 'diagnostics'):
            self.run_link(normal)
        self.child.wait.return_value = 1
        with self.assertRaisesRegex(ValueError, 'Link failed'):
            self.run_link(normal, '/LTCG')


if __name__ == '__main__':
    unittest.main()
