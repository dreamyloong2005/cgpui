"""Offline source-boundary checks for Windows Studio optimization trials."""
from hashlib import sha256
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import tomllib
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_msvc_source as src

ORIGINAL = (src.ROOT / 'mcpp.toml').read_bytes()


class SourceTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.object(src, 'ROOT', self.root))
        self.folder = self.root / 'build' / 'experiment'
        self.folder.parent.mkdir()
        self.source = self.folder / 'source'
        self.files = src.REQUIRED | {'src/widget.cpp', 'examples/dock/build.mcpp', 'third_party/plutovg/source/a.c',
                                     'include/cgpui/detail/widget.hpp', 'src/renderer/generated/vertex.inc'}
        self.excluded = {'src/widget.obj', 'examples/dock/sample.pdf', 'examples/dock/target/old.cpp',
                         'tests/studio/build/sample.cpp', 'scripts/dev/other.ps1', 'src/password.hpp',
                         'src/.git/info.hpp', 'src/.mcpp/cache.hpp', 'src/api_key.h', 'src/credentials/data.cpp'}
        for name in self.files | self.excluded:
            src.write(self.root / name, ORIGINAL if name == 'mcpp.toml' else (name + '\r\n').encode())
        names = self.files | self.excluded | {'../extra.cpp', 'src/../extra.cpp', '/src/not-local.cpp'}
        self.git = self.enterContext(patch.object(src.subprocess, 'check_output', return_value=self.listing(names)))

    @staticmethod
    def listing(names):
        return ('\0'.join(sorted(names)) + '\0').encode()

    def test_three_additive_profiles_leave_ordinary_release_alone(self):
        self.assertEqual(src.PROFILES, ('release', 'ship-size', 'ship-gw', 'ship-lto'))
        settings = tomllib.loads(src.manifest(ORIGINAL).decode())
        profiles = settings['workspace']['profile']
        base = dict(opt=2, ndebug=True, trim_paths=True, debug=False)
        self.assertEqual(profiles.pop('ship-size'), dict(base, opt=1))
        self.assertEqual(profiles.pop('ship-gw'), dict(base, cflags=['/Gw'], dialect_cxxflags=['/Gw']))
        self.assertEqual(profiles.pop('ship-lto'), dict(base, lto=True))
        self.assertEqual(settings, tomllib.loads(ORIGINAL.decode()))
        for invalid in (ORIGINAL.replace(b'msvc@system', b'llvm@system'),
                        ORIGINAL.replace(b'self-contained', b'dynamic'),
                        ORIGINAL.replace(b'"examples/studio"', b'"examples/other"'),
                        ORIGINAL + b'\n[workspace.profile.release]\nopt = 1\n', src.manifest(ORIGINAL)):
            with self.assertRaises(ValueError):
                src.manifest(invalid)

    def test_stages_byte_exact_allowed_files_only_and_hashes_generated_manifest(self):
        identity = src.prepare(self.folder)
        self.assertEqual(self.git.call_args.kwargs['cwd'], self.root)
        self.assertEqual(self.git.call_args.args[0][:6],
                         ['git', 'ls-files', '-z', '--cached', '--others', '--exclude-standard'])
        payload = (self.folder / 'inputs.json').read_bytes()
        self.assertEqual(identity, sha256(payload).hexdigest())
        receipt = json.loads(payload)
        self.assertEqual(receipt['original_manifest_sha256'], sha256(ORIGINAL).hexdigest())
        self.assertEqual((self.root / 'mcpp.toml').read_bytes(), ORIGINAL)
        actual = {p.relative_to(self.source).as_posix() for p in self.source.rglob('*') if p.is_file()}
        self.assertEqual(actual, self.files)
        self.assertEqual(receipt['files'].keys(), actual)
        for name in actual:
            expected = src.manifest(ORIGINAL) if name == 'mcpp.toml' else (self.root / name).read_bytes()
            self.assertEqual((self.source / name).read_bytes(), expected)
            self.assertEqual(receipt['files'][name], sha256(expected).hexdigest())
        # Edits to the real checkout must not affect the staged workspace.
        (self.root / 'src/widget.cpp').write_bytes(b'changed')
        src.check(self.folder, identity)

    def test_no_escape_reuse_or_partial_build_on_missing_inputs(self):
        for invalid in (self.root / 'other', Path('relative'), self.folder.parent):
            with self.assertRaises(ValueError):
                src.prepare(invalid)
        self.git.assert_not_called()
        self.git.return_value = self.listing(self.files - {'tests/studio/native.cpp'})
        with self.assertRaisesRegex(ValueError, 'native.cpp'):
            src.prepare(self.folder)
        self.assertFalse(self.folder.exists())
        self.git.return_value = self.listing(self.files)
        identity = src.prepare(self.folder)
        with self.assertRaises(ValueError):
            src.prepare(self.folder)
        src.check(self.folder, identity)

    def test_inventory_replacement_source_replacement_or_removal(self):
        identity = src.prepare(self.folder)
        for path in (self.folder / 'inputs.json', self.source / 'src/widget.cpp', self.source / 'mcpp.toml'):
            data = path.read_bytes()
            path.write_bytes(data + b' ')
            with self.subTest(name=path.name), self.assertRaises(ValueError):
                src.check(self.folder, identity)
            path.write_bytes(data)
        (self.source / 'src/widget.cpp').unlink()
        with self.assertRaisesRegex(ValueError, 'Missing'):
            src.check(self.folder, identity)

    def test_member_cache_is_only_for_exact_host_build_outputs(self):
        identity = src.prepare(self.folder)
        cache = self.source / 'examples/dock/target/.build-mcpp'
        for leaf in ('build.mcpp.cache', 'build.mcpp.ctx', 'build.mcpp.exe', 'graph.json'):
            src.write(cache / leaf, b'generated')
        src.write(self.source / 'target/x86_64-windows-msvc/build.ninja', b'generated')
        src.check(self.folder, identity)
        for path in (cache / 'extra.cpp', cache / 'graph.json.bak', cache.parent / 'stale.cpp',
                     self.source / 'examples/studio/target/.build-mcpp/graph.json',
                     cache.parent / 'nested/target/.build-mcpp/graph.json', self.source / 'src/new.cpp'):
            src.write(path, b'not a host output')
            with self.subTest(name=path), self.assertRaisesRegex(ValueError, 'unexpected'):
                src.check(self.folder, identity)
            path.unlink()

    def test_redirected_source_not_copied(self):
        path = self.root / 'src/widget.cpp'
        path.unlink()
        try:
            path.symlink_to(self.root / 'src/widget.obj')
        except OSError:
            self.skipTest('Symlink creation unavailable')
        with self.assertRaisesRegex(ValueError, 'ordinary source'):
            src.prepare(self.folder)
        self.assertFalse((self.source / 'mcpp.toml').exists())

    def test_external_build_is_explicit_new_and_keeps_the_same_input_identity(self):
        external = Path(self.enterContext(TemporaryDirectory())).resolve() / 'build'
        external.mkdir()
        folder = external / 'size-01'
        with self.assertRaises(ValueError):
            src.prepare(folder)
        self.assertEqual(src.destination(Path('size-01'), external), folder)
        identity = src.prepare(folder, scratch_build=external)
        self.assertEqual(identity, src.prepare(self.folder))
        src.check(folder, identity)
        with self.assertRaises(ValueError):
            src.prepare(folder, scratch_build=external)

    def test_external_build_rejects_unbounded_outputs_before_staging(self):
        outside = Path(self.enterContext(TemporaryDirectory())).resolve()
        root = outside / 'build'
        root.mkdir()
        for name in ('..', 'a/b', 'out.tmp', 'NUL', 'COM1', 'x:stream', str(root / 'absolute')):
            with self.subTest(name=name), self.assertRaises(ValueError):
                src.destination(Path(name), root)
        for invalid in (Path('build'), outside, self.folder.parent, root / '..' / 'build'):
            with self.subTest(root=invalid), self.assertRaises(ValueError):
                src.prepare(invalid / 'trial', scratch_build=invalid)
        with self.assertRaises(ValueError):
            src.prepare(outside / 'trial', scratch_build=root)
        self.git.assert_not_called()
        self.assertFalse(list(root.iterdir()))


if __name__ == '__main__':
    unittest.main()
