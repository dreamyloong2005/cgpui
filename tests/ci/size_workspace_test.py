"""B2 source-only staging and one-knob profiles. No mcpp invocation."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import tomllib
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from scripts.dev.size_tools import workspace as b2
from scripts.dev.size_tools.compare_models import check_flags


class WorkspaceTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()
        self.output = self.root / 'build' / 'b2'
        self.output.parent.mkdir()
        self.original = (ROOT / 'mcpp.toml').read_bytes()
        (self.root / 'mcpp.toml').write_bytes(self.original)
        self.members, self.required = set(b2.MEMBERS), set(b2.REQUIRED)
        if 'packages/image-codec' in tomllib.loads(self.original.decode())['workspace']['members']:
            self.members.add('packages/image-codec')
            self.required.add('packages/image-codec/mcpp.toml')
        for name in {'packages/renderer/mcpp.toml', 'packages/image-codec/mcpp.toml'} & self.required:
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes((ROOT / name).read_bytes())

    def test_dry_run_isolated_profiles(self):
        with redirect_stdout(StringIO()) as out:
            b2.prepare(self.root, self.output, dry_run=True)
        self.assertFalse(self.output.exists())
        workspace = tomllib.loads(out.getvalue())['workspace']
        self.assertEqual(set(workspace['members']), self.members)
        self.assertEqual(workspace['package']['mcpp'], '>=2026.12.13.2')
        profiles = workspace['profile']
        baseline = dict(opt=2, debug=False, ndebug=True, trim_paths=True, ldflags=['/MAP'])
        self.assertEqual(profiles['ship-base'], baseline)
        self.assertEqual(profiles['ship-size'], dict(baseline, opt=1))
        self.assertEqual(profiles['ship-gw'], dict(baseline, dialect_cxxflags=['/Gw'], cflags=['/Gw']))
        self.assertEqual(profiles['ship-lto'], dict(baseline, lto=True))
        for name in b2.PROFILES:
            del profiles[name]
        self.assertEqual(profiles, tomllib.loads(self.original.decode())['workspace']['profile'])

    def test_stages_only_allowed_sources_and_never_reuses_a_directory(self):
        files = self.required | {'src/renderer/dx12/generated/text_dxil.inc', 'packages/renderer/build.mcpp',
                               'examples/ledger_workbench/main.cpp', 'tests/markdown/editor_test.cpp',
                               'src/charts/series.cpp', 'include/cgpui/ui/detail/test.hpp'}
        excluded = {'target/file.cpp', '.mcpp/env.hpp', '.env', 'scripts/dev/custom.ps1',
                    'examples/ledger_workbench/sample.ledger', 'src/ui/.env', 'src/ui/secrets.json',
                    'src/charts/target/old.cpp', 'src/ui/private/token.hpp', 'examples/workbench/main.cpp',
                    'examples/charts/api_key.hpp', 'src/ui/secrets.hpp', 'src/charts/credentials.h'}
        for name in files | excluded:
            path = self.root / name
            path.parent.mkdir(exist_ok=True, parents=True)
            if not path.exists():
                path.write_bytes(name.encode())
        listing = '\0'.join(files | excluded).encode()
        with (patch.object(b2.subprocess, 'check_output', return_value=listing),
              patch.object(b2.sys, 'platform', 'win32'), patch.object(b2.platform, 'machine', return_value='AMD64'),
              redirect_stdout(StringIO()) as out):
            b2.prepare(self.root, self.output)
        self.assertEqual(out.getvalue().count('-p third_party/plutovg'), 4)
        self.assertEqual({p.relative_to(self.output).as_posix() for p in self.output.rglob('*') if p.is_file()},
                         files | {'mcpp.toml'})
        with self.assertRaises(FileExistsError):
            b2.prepare(self.root, self.output)
        self.assertEqual((self.root / 'mcpp.toml').read_bytes(), self.original)

    def test_rejects_source_tree_and_missing_inputs(self):
        with self.assertRaisesRegex(ValueError, 'outside'):
            b2.prepare(self.root, self.root / 'src')
        with patch.object(b2.subprocess, 'check_output', return_value=b'src/charts/series.cpp\0'):
            with self.assertRaisesRegex(ValueError, 'missing build inputs'):
                b2.sources(self.root)

    def test_unsupported_target_does_not_stage_anything(self):
        with patch.object(b2.platform, 'machine', return_value='arm64'):
            with self.assertRaisesRegex(ValueError, 'Windows x64'):
                b2.prepare(self.root, self.output)
        self.assertFalse(self.output.exists())

    def test_models_reuse_real_tests_and_production_units(self):
        original = (self.root / 'mcpp.toml').read_text('utf-8')
        text = b2.manifest(original, models=True, codec='packages/image-codec' in self.members)
        staged = tomllib.loads(text)['workspace']
        for name, (test, *units) in b2.MODELS.items():
            self.assertIn('models/' + name, staged['members'])
            for item in ['tests/' + test, *('src/' + unit for unit in units)]:
                self.assertTrue(b2.selected(item) and (ROOT / item).is_file(), item)
        b2.add_models(self.output)
        for name, (test, *units) in b2.MODELS.items():
            folder = self.output / 'models' / name
            config = tomllib.loads((folder / 'mcpp.toml').read_text('utf-8'))
            self.assertEqual(config['targets']['b2_' + name]['main'], '../../tests/' + test)
            self.assertEqual(config['build']['sources'], ['../../src/' + u for u in units])
            self.assertNotIn('dependencies', config)
        # Do not derive this oracle from MODELS: these are the actual link
        # dependencies of Document, not the editor or the whole UI package.
        self.assertCountEqual(b2.MODELS['incremental'], [
            'markdown/incremental_test.cpp', 'markdown/document.cpp', 'markdown/document_blocks.cpp',
            'markdown/document_lines.cpp', 'markdown/table.cpp', 'core/utf8.cpp',
        ])

    def test_missing_model_source_rejected_before_staging(self):
        files = set(self.required)
        for test, *units in b2.MODELS.values():
            files.add('tests/' + test)
            files.update('src/' + u for u in units)
        for path in ('src/core/utf8.cpp', 'src/markdown/table.cpp', 'tests/markdown/incremental_test.cpp'):
            listing = '\0'.join(files - {path}).encode()
            with (self.subTest(path=path), patch.object(b2.subprocess, 'check_output', return_value=listing),
                  patch.object(b2.sys, 'platform', 'win32'), patch.object(b2.platform, 'machine', return_value='AMD64'),
                  self.assertRaisesRegex(ValueError, path)):
                b2.prepare(self.root, self.output, models=True)
            self.assertFalse(self.output.exists())

    def test_model_diagnostic_identifies_missing_duplicate_or_wrong_module(self):
        commands = [{'file': 'D:/b2/models/' + name + '/../../' + ('src/' if i else 'tests/') + unit,
                     'arguments': ['/MT', '/O2', '/DNDEBUG']}
                    for name, group in b2.MODELS.items() for i, unit in enumerate(group)]
        check_flags('release', commands, '')
        table = next(c for c in commands if c['file'].endswith('markdown/table.cpp'))
        with self.assertRaisesRegex(ValueError, 'markdown/table.cpp'):
            check_flags('release', commands + [table], '')
        table['file'] = r'D:\b2\src\ui\table.cpp'
        with self.assertRaisesRegex(ValueError, 'markdown/table.cpp.*ui/table.cpp'):
            check_flags('release', commands, '')
        stale = [c for c in commands if not c['file'].endswith(('utf8.cpp', 'table.cpp'))]
        with self.assertRaisesRegex(ValueError, 'core/utf8.cpp.*markdown/table.cpp'):
            check_flags('release', stale, '')

    def test_missing_or_mixed_profile_flags_fail(self):
        commands = [{'file': file, 'arguments': ['/MT', '/O2', '/DNDEBUG']}
                    for group in b2.MODELS.values() for file in group]
        check_flags('release', commands, '')
        check_flags('ship-base', commands, 'ldflags = /MAP')
        with self.assertRaises(ValueError):
            check_flags('ship-base', commands[:-1], 'ldflags = /MAP')
        with self.assertRaises(ValueError):
            check_flags('ship-size', commands, 'ldflags = /MAP')
        for entry in commands:
            entry['arguments'].append('/GL')
        with self.assertRaises(ValueError):
            check_flags('ship-lto', commands, 'ldflags = /MAP')
        check_flags('ship-lto', commands, 'ldflags = /MAP /LTCG')
        commands[0]['arguments'].append('/Gw')
        with self.assertRaises(ValueError):
            check_flags('ship-lto', commands, 'ldflags = /MAP /LTCG')


if __name__ == '__main__':
    unittest.main()
