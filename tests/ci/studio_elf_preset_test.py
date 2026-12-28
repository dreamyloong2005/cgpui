"""Source isolation and paired Studio ELF build evidence, without invoking mcpp."""
import json
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import tomllib
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_elf_compile as build, studio_elf_inputs as inputs, studio_elf_source as src
from size_tools.svg_elf_graph import LIBS, link_flags

ORIGINAL = (src.ROOT / 'mcpp.toml').read_text('utf8')
SHIP = 'ship-linux'


class StudioPresetTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.dict(os.environ, dict.fromkeys(build.OVERRIDES, '')))
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.folder = self.root / 'trial'
        self.source = self.folder / 'source'
        self.directory = self.source / 'target/x86_64-linux-gnu/0123456789abcdef'

    def test_profile_is_additive_and_root_specific(self):
        workspace = tomllib.loads(src.manifest(ORIGINAL, '/tmp/trial').decode())['workspace']
        remap = ['-ffile-prefix-map=/tmp/trial=.']
        self.assertEqual(workspace['profile'].pop(SHIP), dict(opt=2, debug='lines', ndebug=True, trim_paths=True,
                                                             cflags=remap, ldflags=['-Wl,--gc-sections']))
        self.assertEqual(workspace['target'].pop('cfg(os = "linux")'), dict(build=dict(cxxflags=remap)))
        self.assertEqual(workspace, tomllib.loads(ORIGINAL)['workspace'])
        for original, path in [(ORIGINAL, '/tmp/a b'), (ORIGINAL, 'relative'),
                               (ORIGINAL.replace('self-contained', 'dynamic'), '/tmp/x'),
                               (ORIGINAL.replace('/usr/bin/g++', 'clang++'), '/tmp/x')]:
            with self.assertRaises(ValueError):
                src.manifest(original, path)

    def stage(self):
        checkout = self.root / 'checkout'
        self.enterContext(patch.object(src, 'ROOT', checkout))
        if os.name == 'nt':
            self.enterContext(patch.object(src, 'DRIVERS', ()))
            self.enterContext(patch.object(src, 'manifest', return_value=src.manifest(ORIGINAL, '/tmp/trial')))
        files = src.REQUIRED | {'src/unit.cpp'}
        for name in files:
            src.write(checkout / name, ORIGINAL.encode() if name == 'mcpp.toml' else b'unit\r\n')
        for name in src.DRIVERS:
            src.write(checkout / 'tools/linux-gcc/bin' / name, f'/usr/bin/{name}'.encode())
        listing = files | {'src/target/cache.cpp', 'src/secret.hpp', 'tests/cache.bin', 'src/../unit.cpp'}
        with patch.object(src.subprocess, 'check_output', return_value='\0'.join(listing).encode()):
            return src.prepare(self.folder)

    def test_stage_normalizes_filters_and_checks_all_sources(self):
        self.assertEqual(self.stage(), src.check(self.folder))
        with self.assertRaises(ValueError):
            src.prepare(self.folder)
        unit = self.source / 'src/unit.cpp'
        self.assertEqual(unit.read_bytes(), b'unit\n')
        extra = self.source / 'src/new.cpp'
        extra.write_bytes(b'new')
        with self.assertRaises(ValueError):
            src.check(self.folder)
        extra.unlink()
        unit.write_bytes(b'changed')
        with self.assertRaises(ValueError):
            src.check(self.folder)

    @unittest.skipIf(os.name == 'nt', 'Linux host driver symlinks')
    def test_rejects_redirected_driver(self):
        self.stage()
        driver = self.source / 'tools/linux-gcc/bin/gcc'
        driver.unlink()
        driver.symlink_to('/usr/bin/as')
        with self.assertRaises(ValueError):
            src.check(self.folder)

    def test_refuses_nonclean_workspace_or_invalid_settings_before_launch(self):
        with patch.object(build.subprocess, 'run') as run:
            for profile, jobs in [('dev-lines', 2), (SHIP, 17), (SHIP, True), (SHIP, 1.5)]:
                with self.subTest(jobs=jobs), self.assertRaises(ValueError):
                    build.compile_clean(self.folder, profile, jobs)
            for item in ['.mcpp', 'packages/demo/target']:
                (self.source / item).mkdir(parents=True)
                with self.assertRaises(ValueError):
                    build.compile_clean(self.folder, SHIP, 2)
                (self.source / item).rmdir()
            run.assert_not_called()

    def test_wrapper_receipt_excludes_launch_environment_and_detects_drift(self):
        identity = self.stage()
        artifacts = [dict(name=n, kind='bin', path=str(self.directory / 'bin' / p / n), launch='private-settings')
                     for n, p in build.TARGETS.items()]
        config = dict(profile=SHIP, triple='x86_64-pc-linux-gnu', outputDir=str(self.directory), fingerprint='id')
        data = dict(status='ok', configuration=config, artifacts=artifacts)
        event = dict(kind='mcpp.build', mcpp=dict(version='1'), data=data)

        def invoke(args, **kwargs):
            self.assertEqual(kwargs['cwd'], self.source)
            self.assertEqual(args, ['bash', 'scripts/dev/build.sh', '--profile', SHIP, '--cache', 'local', '-j', '2',
                                    '-p', 'third_party/plutovg', '-p', 'examples/studio', '-p', 'tests/studio',
                                    '--message-format', 'json'])
            src.write(Path(kwargs['env']['MCPP_COMPILE_COMMANDS']), b'[]')
            for item in artifacts:
                src.write(Path(item['path']), b'ELF')
            for name in ['build.ninja', 'mcpp-clean-link.specs']:
                src.write(self.directory / name, b'graph')
            return build.subprocess.CompletedProcess(args, 0, json.dumps(event).encode())

        with (patch.object(build.subprocess, 'run', side_effect=invoke),
              patch.object(build.subprocess, 'check_output', return_value='16.2.1')):
            receipt = build.compile_clean(self.folder, SHIP, 2)
        self.assertEqual(receipt['source_sha256'], identity)
        path = self.folder / 'build/receipt.json'
        self.assertNotIn(b'private-settings', path.read_bytes())
        path.write_text(json.dumps(receipt | dict(triple='other')))
        with self.assertRaisesRegex(ValueError, 'receipt'):
            inputs.verified(self.folder, SHIP)
        path.write_text(json.dumps(receipt))
        (self.directory / 'build.ninja').write_bytes(b'modified')
        with self.assertRaisesRegex(ValueError, 'graph'):
            inputs.verified(self.folder, SHIP)

    def test_entry_only_variation_and_normalized_object_identity(self):
        app, probe = inputs.PROGRAM, inputs.DRIVER
        shared = ['obj/core/12345678/a.o', 'obj/core/12345678/b.o']
        edges = {app: ['obj/cgpui_example-studio/12345678/main.o', *shared],
                 probe: ['obj/cgpui_tests-studio/12345678/native.o', *shared]}
        flags = {app: [], probe: []}
        digest = inputs.alignment(edges, flags)
        self.assertEqual(inputs.alignment(json.loads(json.dumps(edges).replace('12345678', '87654321')), flags), digest)
        with self.assertRaises(ValueError):
            inputs.alignment(edges, flags | {probe: ['-ldl']})
        with self.assertRaises(ValueError):
            inputs.alignment(edges | {probe: [edges[probe][0], *reversed(shared)]}, flags)
        with self.assertRaises(ValueError):
            inputs.alignment({k: [*v, 'obj/core/87654321/a.o'] for k, v in edges.items()}, flags)

    def test_all_units_must_have_exact_profile_and_path_remap(self):
        for owner, name, cc, std in [('vendor_plutovg', 'unit.c', 'gcc', 'c11'),
                                     ('cgpui_core', 'unit.cpp', 'g++', 'c++23')]:
            unit, obj = self.source / 'src' / name, f'obj/{owner}/12345678/unit.o'
            src.write(unit, b'unit')
            src.write(self.directory / obj, b'fixture')
            output = str(self.directory / obj)
            args = [f'/usr/bin/{cc}', f'-std={std}', '-O2', '-ffunction-sections', '-fdata-sections', '-fPIC',
                    '-DNDEBUG', '-g1', '-gz=zlib', f'-ffile-prefix-map={self.source}=.', '-c', str(unit), '-o', output]
            entry = dict(file=str(unit), output=output, directory=str(self.directory), arguments=args)

            def verify(db, profile=SHIP):
                return inputs.compilation(db, self.directory, {'app': [obj]}, profile, self.source)

            ship = verify([entry])
            self.assertEqual(ship['unique_inputs'], {f'/usr/bin/{cc}': 1})
            release = [a for a in args if a not in ('-g1', '-gz=zlib') and not (cc == 'gcc' and 'prefix-map' in a)]
            baseline = verify([entry | dict(arguments=release)], 'release')
            self.assertEqual(ship['common_sha256'], baseline['common_sha256'])
            for db in [[], [entry, dict(arguments=['other'])], [entry | dict(file=__file__)],
                       [entry | dict(directory=str(self.source))],
                       [entry | dict(arguments=[args[0], '-march=native', *args[1:]])],
                       [entry | dict(arguments=[*args[:-4], '-UNDEBUG', *args[-4:]])],
                       [entry | dict(arguments=[a for a in args if 'prefix-map' not in a])],
                       [entry | dict(arguments=[a for a in args if a != '-g1'])]]:
                with self.subTest(owner=owner, db=db), self.assertRaises(ValueError):
                    verify(db)

    def test_ship_link_requires_gc_and_compressed_debug(self):
        flags = ('--sysroot=/ -Wl,--sysroot=/ -Wl,--dynamic-linker=/lib64/ld-linux-x86-64.so.2 '
                 '-L/usr/lib64 -Wl,-rpath,/usr/lib64 -specs=/out/mcpp-clean-link.specs -Wl,--gc-sections '
                 + ' '.join('-l' + lib for lib in sorted(LIBS)) +
                 ' -lxcb-randr -ldl -gz=zlib -static-libstdc++ -Wl,--disable-new-dtags')
        for name in build.TARGETS:
            self.assertEqual(link_flags(dict(ldflags=flags), '/out', None, SHIP, name), flags.split())
            for missing in ['-Wl,--gc-sections', '-gz=zlib']:
                with self.assertRaises(ValueError):
                    link_flags(dict(ldflags=flags.replace(missing, '')), '/out', None, SHIP, name)

if __name__ == '__main__':
    unittest.main()
