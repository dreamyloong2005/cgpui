"""Do not mistake a host SDK, the wrong display, a partial scenario or a smoke for acceptance."""
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from subprocess import CompletedProcess

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import studio_linux
from size_tools.studio_elf_runtime import dependencies, environment, launch, probe


SCENARIO = """studio requested_backend=vulkan requested_system=x11
llvmpipe software=1 system=x11 scale=1 first_data_ms=99 cells=95 vertices=1777
first_pdf_ms=10 pages=300 markdown_blocks=10000
media=skipped reason=audio-not-authorized field_ready_ms=30
marker_pixels=25 ocean_pixels=25 page_pixels=25
shared_slots=1 tiles=12 pages=1 deferred=12 rounds=13 idle_uploads=0 map_wakes=6
studio input=injected physical=unverified grid=ok chart=ok float=ok restore=ok dates=ok markdown=ok pdf=ok map=ok 3d=ok budget=ok frames=50
"""
LOADED = """    linux-vdso.so.1 (0xabc)
    libxcb.so.1 => /usr/lib64/libxcb.so.1 (0x1234)
    /lib64/ld-linux-x86-64.so.2 (0xafff)
    libXau.so.6 => /usr/lib64/libXau.so.6 (0x5678)
"""


class RuntimeTests(unittest.TestCase):
    def test_allowlisted_environment_no_smoke_or_sdk_leak(self):
        dirty = dict(DISPLAY=':1', VK_DRIVER_FILES='/driver', LD_LIBRARY_PATH='/sdk',
                     LD_PRELOAD='wrong', CGPUI_EXIT_AFTER_FIRST_FRAME='1', CGPUI_PDFIUM='/tmp/lib',
                     CGPUI_TEST_AUDIO='1', CGPUI_MEDIA_FILE='/tmp/file.avi', CGPUI_MEDIA_FIXTURE='/tmp')
        with patch.dict(os.environ, dirty, clear=True):
            env = environment('wayland', '/new')
        self.assertEqual(env, dict(HOME='/new', PATH='/usr/bin:/bin', LC_ALL='C', DEBUGINFOD_URLS='',
                                   DISPLAY=':1', VK_DRIVER_FILES='/driver', CGPUI_LINUX_BACKEND='wayland',
                                   CGPUI_RENDERER='vulkan'))

    def test_no_execution_if_not_new_or_overridden(self):
        with TemporaryDirectory() as folder, patch.object(studio_linux, 'prepare') as prepare:
            root = Path(folder).resolve()
            with self.assertRaises(ValueError):
                studio_linux.run(root, 2, (), True)
            with patch.dict(os.environ, CPATH='/other'), self.assertRaises(ValueError):
                studio_linux.run(root / 'new', 2, (), True)
            (root / 'build.ninja').touch()
            with self.assertRaises(ValueError):
                studio_linux.run(root / 'nested', 2, (), True)
            prepare.assert_not_called()

    def test_sysroot_dependencies_include_indirect_without_sdk(self):
        tags = [['NEEDED', 'libxcb.so.1'], ['NEEDED', 'ld-linux-x86-64.so.2']]
        self.assertEqual(len(dependencies(LOADED, tags)), 3)
        for line in (LOADED.replace('/lib64/ld-linux', '/sdk/ld-linux'),
                     LOADED.replace('/usr/', '/sdk/'), LOADED + LOADED, LOADED.replace('so.1 (', 'so.2 ('),
                     LOADED.replace('/usr/lib64/libXau.so.6', 'not found'), ''):
            with self.assertRaises(ValueError):
                dependencies(line, tags)

    def test_full_single_scenario_only(self):
        self.assertEqual(probe(SCENARIO, 'x11'), dict(adapter='llvmpipe', software=True, scale=1))
        for text in (SCENARIO + SCENARIO, SCENARIO + 'studio failed', SCENARIO.replace('x11', 'wayland'),
                     SCENARIO.replace('audio-not-authorized', 'no-native-decoder'),
                     SCENARIO.replace('audio-not-authorized', 'audio-not-authorizedx'),
                     SCENARIO + 'media=resumed muted=1',
                     SCENARIO.replace('idle_uploads=0', 'idle_uploads=8'), SCENARIO.replace('budget=ok', 'budget=okx'),
                     SCENARIO.replace('pages=300', 'pages=30'), SCENARIO.replace('pages=300', 'badpages=300'),
                     SCENARIO.replace('scale=1', 'scale=nan'),
                     SCENARIO.replace('page_pixels=25', 'page_pixels=250'), SCENARIO.replace('map=ok', '')):
            with self.assertRaises(ValueError):
                probe(text, 'x11')

    def test_changed_app_is_not_executed(self):
        with TemporaryDirectory() as directory, patch('subprocess.run') as run:
            root = Path(directory).resolve()
            path = root / 'lab_studio'
            path.write_bytes(b'changed')
            with self.assertRaises(ValueError):
                launch(path, 'wrong', [], {}, root / 'smoke.txt')
            run.assert_not_called()

    def test_runtime_error_is_fatal_even_if_process_returns_zero(self):
        with TemporaryDirectory() as directory, patch('subprocess.run') as run, \
                patch('size_tools.studio_elf_runtime.digest', return_value='expected'):
            root = Path(directory).resolve()
            path = root / 'lab_studio'
            path.touch()

            def callback(args, **kwargs):
                kwargs['stderr'].write(b'presentation failed')
                return CompletedProcess(args, 0)
            run.side_effect = callback
            with self.assertRaisesRegex(ValueError, 'Studio failed'):
                launch(path, 'expected', [], {}, root / 'smoke.txt')
