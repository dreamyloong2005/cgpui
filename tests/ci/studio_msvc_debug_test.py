"""The symbol build consumes only the pinned prior sources and cannot change the four-way matrix."""
from hashlib import sha256
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import tomllib
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import studio_msvc_debug as cli
from size_tools import studio_msvc_source as src
from size_tools.studio_msvc_files import digest, read, save, write

ORIGINAL = (src.ROOT / 'mcpp.toml').read_bytes()


class DebugTests(unittest.TestCase):
    def setUp(self):
        self.base = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.trial = self.base / 'build' / 'original'
        self.dest = self.trial.with_name('experiment')
        self.files = {}
        for name in src.REQUIRED | {'src/renderer/text/demo.cpp'}:
            data = src.manifest(ORIGINAL) if name == 'mcpp.toml' else name.encode()
            write(self.trial / 'source' / name, data)
            self.files[name] = sha256(data).hexdigest()
        self.pin = save(self.trial / 'inputs.json',
                        dict(files=self.files, original_manifest_sha256=sha256(ORIGINAL).hexdigest()))
        self.enterContext(patch.object(cli, 'ROOT', self.base))
        self.enterContext(patch.object(cli, 'os', SimpleNamespace(name='nt')))
        self.enterContext(patch.object(cli.studio_maps, 'preflight', return_value='link.exe'))
        self.enterContext(patch.object(cli, 'tool_ids', return_value={'link.exe': 'A'}))
        self.enterContext(patch('builtins.print'))
        self.build = self.enterContext(patch.object(cli, 'build', return_value={'receipt': 'ok'}))
        self.inspect = self.enterContext(patch.object(cli, 'inspect', return_value=dict(
            tools_sha256=cli.tool_ids('link.exe'), unique_objects=5, languages={'.cpp': 2}, links_sha256={})))

    def invoke(self, **kwargs):
        return cli.run(Path('original'), Path('experiment'), self.pin, **kwargs)

    def test_new_graph_changes_only_the_manifest_and_never_copies_outputs(self):
        write(self.trial / 'source/target/from-release.obj', b'old')
        write(self.trial / 'windows/release/extra.dll', b'old')
        checksum = self.invoke()
        identity = digest(self.dest / 'inputs.json')
        self.build.assert_called_once_with(self.dest, identity, 'ship-lines', configure=False)
        self.inspect.assert_called_once_with(self.dest, identity, 'ship-lines', {'receipt': 'ok'},
                                             'link.exe', configure=False)
        self.assertEqual(checksum, digest(self.dest / 'ship-lines/verified.json'))
        self.assertFalse((self.dest / 'source/target').exists())
        self.assertFalse((self.dest / 'windows').exists())
        src.check(self.trial, self.pin)
        src.check(self.dest, identity)
        inventory = json.loads(read(self.dest / 'inputs.json'))
        self.assertEqual(inventory['parent_inputs_sha256'], self.pin)
        self.assertEqual(set(self.files.items()) - set(inventory['files'].items()),
                         {('mcpp.toml', self.files['mcpp.toml'])})
        workspace = tomllib.loads(read(self.dest / 'source/mcpp.toml').decode())
        settings = workspace['workspace']['profile'].pop('ship-lines')
        self.assertEqual(settings, dict(opt=2, ndebug=True, debug=False, trim_paths=True,
                                        dialect_cxxflags=['/Z7'], cflags=['/Z7']))
        self.assertEqual(workspace, tomllib.loads(src.manifest(ORIGINAL).decode()))
        self.assertNotIn('ship-lines', src.PROFILES)

    def test_configuration_has_no_verified_build_record(self):
        checksum = self.invoke(configure=True)
        self.assertTrue(self.build.call_args.kwargs['configure'])
        self.assertEqual(checksum, digest(self.dest / 'ship-lines/configuration.json'))
        self.assertFalse((self.dest / 'ship-lines/verified.json').exists())

    def test_no_legacy_or_forged_inputs(self):
        pin = self.pin
        self.pin = 'a' * 64
        with self.assertRaisesRegex(ValueError, 'previously pinned'):
            self.invoke()
        self.pin = pin
        (self.trial / 'source/mcpp.toml').write_bytes(ORIGINAL)
        with self.assertRaisesRegex(ValueError, 'Changed'):
            self.invoke()
        self.assertFalse(self.dest.exists())
        self.build.assert_not_called()

    def test_refuse_an_existing_directory_or_extra_member(self):
        write(self.trial / 'source/other.cpp', b'not listed')
        with self.assertRaises(ValueError):
            self.invoke()
        self.dest.mkdir()
        with self.assertRaises(FileExistsError):
            self.invoke()
        self.build.assert_not_called()

    def test_tool_change_is_not_a_verified_build(self):
        self.inspect.return_value['tools_sha256'] = {'link.exe': 'B'}
        with self.assertRaisesRegex(ValueError, 'Changed MSVC tools'):
            self.invoke()
        self.assertFalse((self.dest / 'ship-lines/verified.json').exists())


if __name__ == '__main__':
    unittest.main()
