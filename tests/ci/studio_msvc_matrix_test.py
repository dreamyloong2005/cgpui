"""Check the six-way Windows trial's source and runtime handoff off Windows too."""
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import studio_msvc as cli
from size_tools import studio_links, studio_msvc_matrix as matrix
from size_tools.studio_links import Link


class MatrixTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.out = self.root / 'build' / 'result'
        self.out.parent.mkdir()
        self.target = self.root / 'target' / 'build-id'
        self.target.mkdir(parents=True)
        self.graph = self.target / 'build.ninja'
        self.graph.write_bytes(b'graph')
        self.linker = self.root / 'link.exe'
        self.reader = self.root / 'llvm-symbolizer.exe'
        for tool in ('cl.exe', 'link.exe', 'dumpbin.exe', self.reader.name):
            (self.root / tool).write_bytes(tool.encode())
        self.source = self.target / 'bin' / 'example-studio' / 'lab_studio.exe'
        self.source.parent.mkdir(parents=True)
        self.source.write_bytes(b'original')
        self.data = dict(configuration=dict(profile='release', triple='x86_64-pc-windows-msvc',
                                             fingerprint='f', outputDir=str(self.target)))
        self.members = ['examples/studio']
        self.enterContext(patch.object(cli, 'ROOT', self.root))
        self.enterContext(patch.object(cli, 'os', SimpleNamespace(name='nt')))
        self.enterContext(patch.object(cli.shutil, 'which', return_value=str(self.reader)))
        self.enterContext(patch.object(cli.studio_maps, 'preflight', return_value=self.linker))
        self.enterContext(patch.object(cli, 'fixtures'))
        self.runtime = self.enterContext(patch.object(cli.studio_msvc_runtime, 'verify_runtime', return_value={}))
        self.enterContext(patch.object(matrix, 'ROOT', self.root))
        self.enterContext(patch.object(matrix, 'targets', return_value=(
            self.members, {'lab_studio': 'example-studio'})))
        self.enterContext(patch.object(matrix, 'NAMES', ('lab_studio',)))
        self.enterContext(patch.object(studio_links, 'NAMES', ('lab_studio',)))
        self.enterContext(patch.object(matrix, 'probe_edges', return_value={
            'lab_studio': Link(['obj/a/b.obj'], ['user32.lib'], {})}))
        self.enterContext(patch.object(matrix, 'select_artifacts', return_value={'lab_studio': self.source}))
        self.release = self.enterContext(patch.object(matrix.studio_build, 'release',
                                                     return_value=('version', self.data, [])))
        self.inspect = self.enterContext(patch.object(matrix, 'inspect_inputs', return_value={'object': 'hash'}))
        self.change = lambda: None
        self.enterContext(patch.object(matrix, 'link', side_effect=self.link))

    def link(self, root, target, edge, linker, reader, name, mode, original):
        self.assertEqual(original, b'original')
        image = root / mode / (name + '.exe')
        image.write_bytes(mode.encode())
        row = dict(exe_bytes=len(mode), exe_sha256=matrix.digest(image),
                   pe=dict(direct_imports=['user32.dll']), normalized_pe_sha256='norm')
        if mode == 'pdb':
            (root / 'symbols' / (name + '.pdb')).write_bytes(b'symbols')
            row['pdb'] = dict(sha256=sha256(b'symbols').hexdigest())
            self.change()
        return row

    def test_all_artifacts_checked_before_and_after_runtime(self):
        with patch('builtins.print'):
            cli.run(self.out, True)
        self.release.assert_called_once_with(self.members, jobs=1)
        self.assertEqual(self.inspect.call_count, 2)
        self.runtime.assert_called_once()
        self.assertIn(matrix.digest(self.out / 'links.json'), (self.out / 'runtime.json').read_text())
        with self.assertRaises(FileExistsError):
            cli.run(self.out)
        self.release.assert_called_once()

    def test_reject_changed_graph_and_inputs(self):
        for key, path in [('graph', self.graph), ('tool', self.linker), ('exe', self.source),
                          ('image', self.out / 'icf/lab_studio.exe'),
                          ('pdb', self.out / 'symbols/lab_studio.pdb'),
                          ('extra', self.out / 'both/private.dll')]:
            dest = self.out.parent / key
            if path.is_relative_to(self.out):
                path = dest / path.relative_to(self.out)
            original = path.read_bytes() if path.exists() else None
            self.change = lambda: path.write_bytes(b'changed')
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, 'changed|Changed|Unexpected files'):
                cli.run(dest, True)
            self.assertFalse((dest / 'links.json').exists())
            if original:
                path.write_bytes(original)
        self.change = lambda: None
        self.inspect.side_effect = [{'object': 'hash'}, {'object': 'changed'}]
        with self.assertRaisesRegex(ValueError, 'changed during measurement'):
            cli.run(self.out, True)
        self.runtime.assert_not_called()

    def test_reject_runtime_drift_without_losing_link_evidence(self):
        def mutate(root, programs):
            (root / 'pdb/lab_studio.exe').write_bytes(b'changed')
            return {}
        self.runtime.side_effect = mutate
        with patch('builtins.print'), self.assertRaisesRegex(ValueError, 'Changed staged image'):
            cli.run(self.out, True)
        self.assertTrue((self.out / 'links.json').exists())
        self.assertFalse((self.out / 'runtime.json').exists())

    def test_reject_replaced_link_report_during_runtime(self):
        def replace(root, programs):
            (root / 'links.json').write_bytes(b'{}')
            return {}
        self.runtime.side_effect = replace
        with patch('builtins.print'), self.assertRaisesRegex(ValueError, 'Changed link report'):
            cli.run(self.out, True)
        self.assertFalse((self.out / 'runtime.json').exists())


if __name__ == '__main__':
    unittest.main()
