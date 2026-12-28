"""Offline Win32 link-trial capture and Studio injection contracts."""
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_windows_test import pixels, trace

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_msvc_runtime as runtime, svg_native as native

PROBE = """studio requested_backend={backend} requested_system=win32
Adapter software=0 system=win32 scale=1 first_data_ms=85 cells=95 vertices=2613
first_pdf_ms=21.3 pages=300 markdown_blocks=10000
slow_frame=16 phase=field total_ms=123 pacing_ms=0 prep_ms=3.7 acquire_ms=0 record_ms=2 submit_ms=0 present_ms=1
field_ready_ms=98.2 tile_uploads=6 scene_renders=1
media=playing muted=1 played=8640 pts_us=160000 uploads=5 dropped=0 underruns=0
marker_pixels=16 ocean_pixels=20 page_pixels=20
media=hidden ticking=0 played=9120 pts_us=160000
shared_slots=1 tiles=12 pages=1 deferred=12 rounds=13 idle_uploads=0 map_wakes=3 pdf_wakes=4 map_peak=500 pdf_peak=600
media=resumed muted=1 played=15840 pts_us=320000 uploads=9 dropped=1 underruns=0
studio input=injected physical=unverified grid=ok chart=ok float=ok restore=ok dates=ok markdown=ok pdf=ok map=ok \
3d=ok budget=ok frames=58 frame_p50_ms=2.1 frame_p95_ms=12 max_frame_ms=123 total_ms=1200
"""


class RuntimeTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        env = dict(CGPUI_TEST_AUDIO='1')
        for key in ('CGPUI_PDFIUM', 'CGPUI_PDF_FIXTURE', 'CGPUI_MEDIA_FILE'):
            path = self.root / key
            path.write_bytes(key.encode())
            env[key] = str(path)
        self.enterContext(patch.dict(os.environ, env))
        self.variants = ('release', 'opt-a', 'opt_b')
        self.programs = {name: {v: dict(exe_sha256='a' * 64) for v in self.variants}
                         for name in (*native.NAMES, native.STUDIO, *native.PROBES.values())}
        self.changed, self.diagnostic, self.replace = False, b'', (b'', b'')
        self.execute = self.enterContext(patch.object(native, 'execute', side_effect=self.launch))
        self.desktop = dict(session='unlocked', remote=False, ac_line=1)
        self.session = self.enterContext(patch.object(runtime, 'session', return_value=self.desktop))
        self.digest = self.enterContext(patch.object(runtime, 'digest', return_value='a' * 64))

    def launch(self, binary, log, args, extra=None, timeout=60):
        self.assertIn(binary.parent.name, self.variants)
        log.with_suffix('.err').write_bytes(self.diagnostic)
        if extra is not None:
            backend = extra['CGPUI_RENDERER']
            self.assertEqual(extra['CGPUI_TEST_AUDIO'], '1')
            if binary.stem == native.STUDIO:
                self.assertNotIn('CGPUI_EXIT_AFTER_FIRST_FRAME', extra)
                self.assertEqual(args, [backend, '--system', 'win32'])
                log.write_text(PROBE.format(backend=backend), encoding='utf8')
            else:
                self.assertEqual(extra['CGPUI_EXIT_AFTER_FIRST_FRAME'], '1')
                self.assertFalse(args)
                log.touch()
            return
        backend, mode, raw = args
        workload = 'svg' if 'svg' in binary.name else 'bitmap'
        sample = trace(mode, workload).replace(b'dx12', backend.encode())
        altered = workload == 'svg' and binary.parent.name == 'opt-a'
        log.write_bytes(sample.replace(*self.replace) if altered or backend == 'vulkan' else sample)
        raw.mkdir()
        for i in range(3):
            content = pixels(i == 1)
            # Allow backend-specific bytes outside the control patches.
            if (backend == 'vulkan') != (altered and self.changed):
                content = b'x' + content[1:]
            (raw / f'{i}.rgba').write_bytes(content)

    def test_each_program_each_backend_each_variant(self):
        result = runtime.verify_runtime(self.root, self.programs)
        self.assertFalse(result['physical_input'])
        self.assertEqual(set(result['cases']), {'dx12', 'vulkan'})
        self.assertNotIn(str(self.root), str(result))
        self.assertEqual(len(result['fixture_sha256']), 3)
        self.assertEqual(self.execute.call_count, 2 * 14 * len(self.variants))
        self.assertEqual([c.args[0] for c in self.digest.call_args_list],
                         [c.args[0] for c in self.execute.call_args_list for _ in range(2)])
        for case in result['cases'].values():
            self.assertEqual(set(case['studio']), set(self.variants))
            self.assertEqual(len(case['studio']['release']['smoke']), 11)
            self.assertEqual(set(case['traces']), {'svg', 'bitmap'})
        with self.assertRaises(FileExistsError):
            runtime.verify_runtime(self.root, self.programs)

    def test_incomplete_stage_and_no_audio(self):
        with patch.dict(os.environ, CGPUI_TEST_AUDIO='0'), self.assertRaises(ValueError):
            runtime.verify_runtime(self.root, self.programs)
        del self.programs['lab_media']['release']
        with self.assertRaises(ValueError):
            runtime.verify_runtime(self.root, self.programs)
        self.execute.assert_not_called()

    def test_requires_local_unlocked_ac(self):
        for change in (dict(session='locked'), dict(session='unknown'), dict(remote=True), dict(ac_line=0)):
            self.session.return_value = self.desktop | change
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, 'desktop'):
                runtime.verify_runtime(self.root, self.programs)
        self.execute.assert_not_called()

    def test_session_checked_even_after_final_studio_probe(self):
        count = 2 * len(self.programs) * len(self.variants)
        self.session.side_effect = lambda: (self.desktop if self.execute.call_count < count else
                                            self.desktop | dict(session='locked'))
        with self.assertRaisesRegex(ValueError, 'session'):
            runtime.verify_runtime(self.root, self.programs)
        self.assertEqual(self.execute.call_count, count)

    def test_changed_exe_stops_before_launch(self):
        self.digest.side_effect = lambda path: 'b' * 64 if path.stem == native.STUDIO else 'a' * 64
        with self.assertRaisesRegex(ValueError, 'executable'):
            runtime.verify_runtime(self.root, self.programs)
        self.assertFalse(any(c.args[0].stem == native.STUDIO for c in self.execute.call_args_list))

    def test_software_or_changed_adapter(self):
        for before, after in ((b'dx12 0', b'dx12 1'), (b'123 42', b'123 43'),
                              (b'vulkan 0 123 42', b'vulkan 0 123 44')):
            self.replace = (before, after)
            folder = self.root / after.decode()
            folder.mkdir()
            with self.subTest(after=after), self.assertRaises(ValueError):
                runtime.verify_runtime(folder, self.programs)

    def test_runtime_diagnostic_on_success(self):
        self.diagnostic = b'warning'
        with self.assertRaisesRegex(ValueError, 'diagnostics'):
            runtime.verify_runtime(self.root, self.programs)

    def test_variant_pixels_even_outside_control_patches(self):
        self.changed = True
        with self.assertRaisesRegex(ValueError, 'Pixel mismatch'):
            runtime.verify_runtime(self.root, self.programs)

    def test_changed_inputs(self):
        def mutate(*args, **kwargs):
            self.launch(*args, **kwargs)
            (self.root / 'CGPUI_MEDIA_FILE').write_bytes(b'changed')
        self.execute.side_effect = mutate
        with self.assertRaisesRegex(ValueError, 'fixture'):
            runtime.verify_runtime(self.root, self.programs)

    def test_probe_contract(self):
        text = PROBE.format(backend='dx12')
        device = dict(backend='dx12', adapter='Adapter', scale=1)
        scenario = runtime.probe(text, device)
        self.assertEqual((scenario['map_wakes'], scenario['pdf_wakes']), (3, 4))
        self.assertEqual((scenario['map_peak'], scenario['pdf_peak']), (500, 600))
        for before, after in [('unverified', 'verified'), ('=dx12', '=vulkan'), ('map=ok', 'map=no'),
                              ('map_wakes=3', 'map_wakes=0'), ('pdf_wakes=4', 'pdf_wakes=0'),
                              ('map_peak=500', 'map_peak=0'), ('pdf_peak=600', 'pdf_peak=0'),
                              ('map_peak=500', 'map_peak=33554433'), ('phase=field', 'phase=failed extra'),
                              ('=playing', '=skipped'), ('320000', '319999'), ('15840', '9120'),
                              ('uploads=9', 'uploads=5'), ('pixels=16', 'pixels=15'), ('rounds=13', 'rounds=12'),
                              ('deferred=12', 'deferred=0'), ('idle_uploads=0', 'idle_uploads=1')]:
            with self.subTest(before=before), self.assertRaises(ValueError):
                runtime.probe(text.replace(before, after), device)


if __name__ == '__main__':
    unittest.main()
