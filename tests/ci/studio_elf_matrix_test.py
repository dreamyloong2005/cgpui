"""The whole GCC graph must agree before timings and step-by-step costs are comparable."""
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
import tomllib
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import studio_linux
from size_tools import studio_elf_objects as objects, studio_elf_environment as host
from size_tools.studio_elf_matrix import programs, sizes
from size_tools.studio_elf_profiles import CANDIDATES, MATRIX
from size_tools.studio_elf_source import manifest, ROOT
from size_tools.svg_elf_build import commands
from size_tools.svg_elf_graph import LIBS, link_flags
from studio_elf_compare_test import fixture


def controls():
    trials = {}
    for name, profile in MATRIX.items():
        t = fixture(name, profile)
        row = t['variants'][t['matched']]
        t['variants'] = {t['matched']: row}
        t['maps'] = dict(text_bytes=123)
        t['runtime']['cases']['x11']['first_frames'] = 2
        t['runtime']['stack_system'] = 'x11'
        if profile != 'release':
            row['bundle'].update(build_id=row['build_id'], resources={'pages': 300})
            row['bundle']['runtime']['sha256'] = name
        else:
            row['exe_zip_bytes'] = 300
        trials[name] = t
    return trials


class MatrixTests(unittest.TestCase):
    def test_profile_options_are_concrete_for_both_compilers(self):
        original = (ROOT / 'mcpp.toml').read_text('utf8')
        for name, variant in CANDIDATES.items():
            config = tomllib.loads(manifest(original, '/tmp/case', name).decode())['workspace']['profile'][name]
            self.assertEqual((config['opt'], config.get('lto', False)), (variant.opt, variant.lto))
            for compiler, standard, owner in [('gcc', 'c11', 'vendor_plutovg'), ('g++', 'c++23', 'cgpui_ui')]:
                path = f'obj/{owner}/11/test.o'
                args = [f'/usr/bin/{compiler}', f'-std={standard}', *variant.flags(), '-g1', '-gz=zlib', '-fPIC',
                        '-ffunction-sections', '-fdata-sections', '-DNDEBUG', '-o', path]

                def verify(values):
                    return commands([dict(arguments=values, directory='out')], Path('out'), {'app': [path]}, name)
                self.assertEqual(verify(args)['unique_inputs'], {f'/usr/bin/{compiler}': 1})
                for bad in (args + ['-O2'], args + ['-fno-lto'], [arg for arg in args if arg != variant.flags()[0]]):
                    with self.assertRaises(ValueError):
                        verify(bad)
        with self.assertRaises(ValueError):
            manifest(original, '/tmp/case', 'custom')

    def test_lto_link_is_required_only_for_lto_build(self):
        flags = ('--sysroot=/ -Wl,--sysroot=/ -Wl,--dynamic-linker=/lib64/ld-linux-x86-64.so.2 '
                 '-L/usr/lib64 -Wl,-rpath,/usr/lib64 -specs=/out/mcpp-clean-link.specs -Wl,--gc-sections '
                 + ' '.join('-l' + lib for lib in sorted(LIBS)) +
                 ' -lxcb-randr -ldl -flto -gz=zlib -static-libstdc++ -Wl,--disable-new-dtags')
        for profile in CANDIDATES:
            expected = flags if profile == 'ship-lto' else flags.replace(' -flto', '')
            self.assertEqual(link_flags(dict(ldflags=expected), '/out', None, profile, 'lab_studio'), expected.split())
            wrong = flags if profile != 'ship-lto' else flags.replace(' -flto', '')
            with self.assertRaises(ValueError):
                link_flags(dict(ldflags=wrong), '/out', None, profile, 'lab_studio')

    def test_gcc_lto_payload_and_unattributed_partition(self):
        opts = (b'.gnu.lto_.opts', 1, 0, 7)
        ir = (b'.gnu.lto_.decls.1', 1, 7, 1)
        data = b"'-flto'\0"
        empty = (b'.gnu.lto_.symtab.1', 1, 8, 0)
        with patch.object(objects, 'section_table', return_value=[opts, ir, empty]):
            self.assertTrue(objects.plugin_input(data))
            with self.assertRaises(ValueError):
                objects.plugin_input(b'unknown!')
        for sections in ([opts], [ir], [empty], [opts, opts, ir], [opts, empty], [opts, (*ir[:3], 0), empty],
                         [opts, ir, (empty[0], 8, 8, 0)]):
            with patch.object(objects, 'section_table', return_value=sections), self.assertRaises(ValueError):
                objects.plugin_input(data)
        self.assertEqual(objects.owner('/tmp/ccAgTN04.ltrans12.ltrans.o'),
                         ('<gcc-lto>', '<gcc-lto>/partition-12'))
        with self.assertRaises(ValueError):
            objects.owner('/tmp/invalid.ltrans.o')

    def test_step_reference_is_same_optimization_without_lto(self):
        runs = controls()
        runs['os']['variants']['gc']['bundle']['runtime_bytes'] = 350
        runs['os-lto']['variants']['gc']['bundle']['runtime_bytes'] = 330
        report = sizes(runs)
        self.assertEqual(report['os-lto']['step_saved_bytes'], 20)
        self.assertEqual(report['os']['step_saved_bytes'], 50)
        self.assertEqual(report['os-lto']['saving_vs_release_pct'], 67)
        self.assertEqual(report['os-lto']['with_provider_bytes'], 430)
        self.assertIsNone(report['baseline']['symbol_bytes'])

    def test_incompatible_timing_candidates_rejected(self):
        root, trials = Path('results'), controls()
        apps, drivers = programs(root, trials, ('x11',))
        self.assertEqual(apps['baseline'][0], root / 'baseline/direct/lab_studio')
        self.assertEqual(apps['oz'], (root / 'oz/gc/unpacked/lab_studio', 'oz'))
        self.assertEqual(drivers['os'][0], root / 'os/lab_studio_probe')
        for path in ('build.link_flags_sha256', 'build.compilation.common_sha256', 'runtime.cases.x11.device',
                     'runtime.initial_libraries', 'variants.gc.bundle.resources', 'variants.gc.bundle.build_id',
                     'runtime.stack', 'runtime.stack_system'):
            wrong = deepcopy(trials)
            parts = path.split('.')
            target = wrong['os-lto']
            for part in parts[:-1]:
                target = target[part]
            target[parts[-1]] = None
            with self.subTest(path=path), self.assertRaises(ValueError):
                programs(root, wrong, ('x11',))

    def test_matrix_switch_and_counts(self):
        with (patch.object(studio_linux.sys, 'platform', 'linux'),
              patch.object(studio_linux.platform, 'machine', return_value='x86_64'),
              patch.object(studio_linux, 'run') as run, patch('builtins.print')):
            self.assertEqual(studio_linux.main(['new', '--system', 'both', '--matrix']), 0)
            self.assertEqual(run.call_args.args[2:], (('wayland', 'x11'), False, (30, 30)))
            with patch('sys.stderr'):
                for args in (['--prepare-only', '--matrix'], ['--system', 'x11', '--scenarios', '2'],
                             ['--system', 'x11', '--matrix', '--launches', '0']):
                    with self.assertRaises(SystemExit):
                        studio_linux.main(['new', *args])

    def test_driver_metadata_has_no_source_paths_and_power_drift_is_rejected(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            icd = root / 'private.json'
            icd.write_text('{"ICD":{"api_version":"1.4.1","library_path":"/private/libgpu.so"}}')
            records = host.drivers(str(icd))
            self.assertIsNone(host.drivers(None))
            self.assertNotIn('private', str(records))
            self.assertEqual(records[0]['library'], 'libgpu.so')
            self.assertIsNone(host.state(root)['online_power_sources'])
            ac = root / 'class/power_supply/AC/online'
            ac.parent.mkdir(parents=True)
            ac.write_text('1')
            initial = host.state(root)
            ac.write_text('0')
            with patch.object(host, 'snapshot', return_value=host.state(root)), self.assertRaises(ValueError):
                host.unchanged(initial)
            with self.assertRaises(ValueError):
                host.drivers('relative.json')
