"""Linux studio coverage, data accounting, and rejection of incomplete trial evidence."""
from hashlib import sha256
import os
from pathlib import Path
from struct import pack_into
from subprocess import CompletedProcess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_elf_media_test import component_inputs
from studio_elf_symbols_test import image
from studio_windows_test import pixels, trace

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import svg_linux
from size_tools.svg_elf_graph import objects, owners
from size_tools.svg_elf_size import footprint
from size_tools.svg_targets import targets, STUDIO
from size_tools.svg_native import studio_runs


class ElfStageTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()

    def test_studio_programs_require_their_own_linux_providers(self):
        members, names = targets(True, media=False)
        self.assertEqual(len(names), 13)
        self.assertNotIn('examples/media', members)
        self.assertNotIn('lab_media', names)
        self.assertIn('lab_media', targets(True)[1])
        self.assertNotIn('cgpui_media', owners('lab_empty'))
        self.assertNotIn('cgpui_pdfium', owners('lab_markdown'))
        self.assertIn('cgpui_pdfium', owners('lab_pdf'))
        studio = {'cgpui_media', 'cgpui_media-player', 'cgpui_media-avi', 'cgpui_media-mjpeg', 'cgpui_media-pulse'}
        for name in targets(True)[1]:
            expected = studio if name in (STUDIO, 'lab_studio') else set()
            if name == 'lab_media':
                expected = studio | {'cgpui_media-sndfile', 'cgpui_media-pulse-devices'}
            self.assertEqual({n for n in owners(name) if n.startswith('cgpui_media')}, expected, name)
        self.assertEqual(owners(STUDIO) - owners('lab_studio'), {'cgpui_tests-studio'})
        with self.assertRaisesRegex(ValueError, 'release'):
            svg_linux.run(self.root / 'run', 'dev-lines', ['x11'], True)

    def test_pulse_device_snapshot_and_watch_are_a_separate_pair(self):
        optional = 'cgpui_media-pulse-devices'
        prefix = f'obj/{optional}/1234abcd/__ws/src/media/pulse/'
        pair = [prefix + leaf for leaf in ('pulse_devices.o', 'pulse_watch.o')]
        for name in ('lab_media', 'lab_studio', STUDIO):
            base = [path for path in component_inputs(name) if not path.startswith(f'obj/{optional}/')]
            paths = base + (pair if name == 'lab_media' else [])
            self.assertEqual(objects(name, paths).get(optional, 0), 2 if name == 'lab_media' else 0)
            for endpoint in pair:
                for owner in ('cgpui_media-pulse', 'cgpui_media', 'cgpui_ui'):
                    with self.subTest(name=name, path=endpoint, owner=owner), self.assertRaisesRegex(ValueError, name):
                        objects(name, paths + [endpoint.replace(optional, owner)])
                with self.assertRaisesRegex(ValueError, name):
                    objects(name, paths + [endpoint.replace('1234abcd', '11223344')])
                if name == 'lab_media':
                    for replacement in ([], [prefix + 'other.o'], [endpoint.replace('/pulse/', '/other/')]):
                        with self.assertRaisesRegex(ValueError, name):
                            objects(name, [p for p in paths if p != endpoint] + replacement)

    def test_verify_linux_probe_system_media_skip_and_adapter(self):
        def launch(command, *, cwd, env, stdout, stderr, timeout):
            binary, *args = command
            self.assertEqual(env['CGPUI_LINUX_BACKEND'], 'wayland')
            self.assertFalse(env.keys() & audio.keys())
            self.assertEqual(env['CGPUI_PDF_FIXTURE'], '/test.pdf')
            self.assertFalse(binary.suffix)
            if binary.name != STUDIO:
                self.assertEqual(env['CGPUI_EXIT_AFTER_FIRST_FRAME'], '1')
                self.assertNotEqual(binary.name, 'lab_media')
                return CompletedProcess(command, 0)
            self.assertEqual(args, ['vulkan', '--system', 'wayland'])
            self.assertNotIn('CGPUI_EXIT_AFTER_FIRST_FRAME', env)
            stdout.write(f'Mesa software=1 system=wayland scale=1 first_data_ms=17\n'
                         f'media=skipped reason={reason}\nidle_uploads=0\n'
                         'studio input=injected physical=unverified budget=ok\n'.encode())
            return CompletedProcess(command, 0)
        audio = dict(CGPUI_TEST_AUDIO='1', CGPUI_MEDIA_FILE='/file.avi', CGPUI_MEDIA_FIXTURE='/tmp')
        inputs = dict(audio, CGPUI_PDF_FIXTURE='/test.pdf')
        with patch.dict(os.environ, audio), patch('size_tools.svg_native.subprocess.run', side_effect=launch):
            for adapter, reason in [('Mesa', 'audio-not-authorized'), ('Other', 'audio-not-authorized'),
                                    ('Mesa', 'no-native-decoder')]:
                root = self.root / (adapter + reason)
                (root / 'wayland').mkdir(parents=True)
                device = dict(adapter=adapter, scale=1.0, software=True)
                if adapter == 'Mesa' and reason == 'audio-not-authorized':
                    results = studio_runs(root, 'vulkan', inputs, device, 'wayland', ['direct', 'gc'])
                    self.assertEqual(len(results['gc']['smoke']), 10)
                else:
                    with self.assertRaisesRegex(ValueError, 'Incomplete Studio'):
                        studio_runs(root, 'vulkan', inputs, device, 'wayland', ['direct'])

    def test_symbol_evidence_checked_separately_from_executable(self):
        (self.root / 'gc').mkdir()
        (self.root / 'gc/probe').write_bytes(b'ELF')
        (self.root / 'symbols/gc').mkdir(parents=True)
        path = self.root / 'symbols/gc/entry.debug'
        path.write_bytes(b'lines')
        row = dict(exe_sha256=sha256(b'ELF').hexdigest(), debug_file=path.name,
                   debug_sha256=sha256(b'lines').hexdigest())
        data = dict(profile='dev-lines', programs={'probe': {'gc': row}})
        svg_linux.check(self.root, data)
        path.write_bytes(b'stale')
        with self.assertRaisesRegex(ValueError, 'symbols'):
            svg_linux.check(self.root, data)

    def test_pixel_mutation_in_combined_variant_rejected(self):
        def launch(binary, log, args, extra):
            self.assertEqual(extra, {'CGPUI_LINUX_BACKEND': 'x11'})
            if args[1] == 'steady':
                header = trace('steady', 'bitmap').splitlines()[0].replace(b'dx12', b'vulkan')
                frames = [f'{i+1} 40 12 3 {24576 if i < 2 else 0} {i % 2}' for i in range(int(args[2]))]
                log.write_bytes(header + b'\n' + '\n'.join(frames).encode())
                return
            self.assertEqual(args[:2], ['vulkan', 'pixels'])
            log.write_bytes(trace('pixels', 'bitmap').replace(b'dx12', b'vulkan'))
            args[-1].mkdir()
            for i in range(3):
                raw = pixels(i == 1)
                if binary.parent.name == 'gc_archive':
                    raw = b'x' + raw[1:]
                (args[-1] / f'{i}.rgba').write_bytes(raw)
        with (patch.object(svg_linux, 'VARIANTS', ['direct', 'gc_archive']),
              patch.object(svg_linux, 'execute', side_effect=launch),
              patch('builtins.print'), self.assertRaisesRegex(ValueError, 'ELF image mismatch')):
            svg_linux.exercise(self.root, 'x11')

    def test_unloaded_zero_fill_is_not_an_executable_file_cost(self):
        data = bytearray(image().replace(b'.symtab', b'.bss' + bytes(3)))
        # Replace fixture's last section with SHT_NOBITS whose size exceeds the file.
        pack_into('<I', data, 6 * 64 + 4, 8)
        pack_into('<Q', data, 6 * 64 + 32, 10_000)
        counts = footprint(data, 'probe')
        self.assertEqual(counts['nobits'], {'.bss': 10_000})
        self.assertEqual(sum(counts['file_sections'].values()) + counts['non_section_bytes'], len(data))
        self.assertEqual(counts, footprint(data, 'probe'))
        self.assertGreater(counts['exe_zip_bytes'], 0)
        pack_into('<Q', data, 3 * 64 + 24, 64)
        # Force one file-backed section to overlap another.
        pack_into('<Q', data, 4 * 64 + 24, 64)
        with self.assertRaisesRegex(ValueError, 'Overlapping'):
            footprint(data, 'probe')


if __name__ == '__main__':
    unittest.main()
