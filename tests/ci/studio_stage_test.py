"""Program isolation and native window staging checks (no host compiler required)."""
from hashlib import sha256
import os
from pathlib import Path
from subprocess import CompletedProcess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_links_test import fixture

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools.svg_native import check_programs, execute, fixtures, studio_runs
from size_tools.svg_stage import probe_edges, PROBES, STUDIO

PROBE_ROOT = 'obj/cgpui_tests-svg-windows/0ccfcd25/'
STUDIO_ROOT = 'obj/cgpui_tests-studio/e0ebfb87/'
ENTRY = 'obj/cgpui_example-studio/e0ebfb87/main.obj'


def graph():
    lines = fixture().splitlines()
    start = next(i for i, line in enumerate(lines) if 'lab_empty.exe' in line)
    end = next(i for i, line in enumerate(lines) if 'lab_dock.exe' in line)
    probe = '\n'.join(lines[start:end]).replace('component-lab', 'tests-svg-windows')
    for name, entry in zip(PROBES.values(), ('bitmap', 'vector')):
        lines.append(probe.replace('lab_empty', name).replace('obj/cgpui_tests-svg-windows/a1/__ws/src/entry.obj',
            ' '.join(PROBE_ROOT + stem + '.obj' for stem in (entry, 'window', 'trace'))))
    index = next(i for i, line in enumerate(lines) if 'lab_studio.exe' in line)
    scene = lines[index] = lines[index].replace('obj/cgpui_example-studio/a1/__ws/src/entry.obj',
                                               ENTRY + ' ' + ENTRY.replace('main.obj', 'panels.obj'))
    lines.append(scene.replace('bin/example-studio/lab_studio.exe', 'bin/tests-studio/lab_studio_probe.exe')
                 .replace(ENTRY, STUDIO_ROOT + 'native.obj ' + STUDIO_ROOT + 'stream_probe.obj'))
    return '\n'.join(lines)


class StageTests(unittest.TestCase):
    def test_bitmap_is_not_an_svg_consumer(self):
        raw = graph()
        self.assertEqual(set(probe_edges(raw, False)), set(PROBES.values()))
        self.assertEqual(len(probe_edges(raw, True)), 14)
        for old, new in [('bitmap.obj', 'vector.obj'), ('trace.obj', 'unexpected.obj'),
                         ('lab_svg_window.exe', 'other.exe'), ('bitmap.obj', 'bitmap.obj obj/cgpui_ui-testing/x.obj'),
                         (STUDIO_ROOT + 'native.obj', '')]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                probe_edges(raw.replace(old, new), True)

    def test_studio_probe_uses_native_entry_and_shared_application_objects(self):
        prefix, probe = graph().split('lab_studio_probe.exe')
        for old, new in [('native.obj', 'stream_main.obj'), ('native.obj', 'native.obj ' + ENTRY),
                         (STUDIO_ROOT + 'stream_probe.obj', 'obj/cgpui_tests-studio/aabbccdd/stream_probe.obj'),
                         ('obj/cgpui_ui/b.obj', 'obj/cgpui_ui/other.obj')]:
            self.assertIn(old, probe)
            with self.subTest(new=new), self.assertRaises(ValueError):
                probe_edges(prefix + 'lab_studio_probe.exe' + probe.replace(old, new), True)

    def test_only_probe_entry_point_may_differ(self):
        prefix, probes = graph().split('lab_bitmap_window.exe', 1)
        ui = 'obj/cgpui_ui/b.obj'
        shared = PROBE_ROOT + 'window.obj ' + PROBE_ROOT + 'trace.obj'
        for old, changed in [(ui, ui + ' obj/cgpui_ui/extra.obj'), (ui, ui.replace('b.obj', 'x.obj')),
                             (shared, ' '.join(reversed(shared.split()))), ('bitmap.obj', 'other/bitmap.obj'),
                             ('0ccfcd25', 'aaaaaaaa'), ('shell32.lib user32.lib', 'user32.lib shell32.lib'),
                             ('gdi32.lib', 'gdi32.lib gdi32.lib')]:
            self.assertIn(old, probes)
            for studio in (False, True):
                with self.subTest(changed=changed, studio=studio), self.assertRaises(ValueError):
                    probe_edges(prefix + 'lab_bitmap_window.exe' + probes.replace(old, changed, 1), studio)

    def test_matching_probes_still_require_unique_objects_and_one_driver_instance(self):
        raw = graph()
        for old, new in [('window.obj', 'other/window.obj'), ('0ccfcd25/window.obj', 'aaaaaaaa/window.obj'),
                         ('trace.obj', 'trace.obj obj/cgpui_ui/b.obj'), ('trace.obj', 'trace.obj obj/cgpui_ui/B.obj')]:
            with self.subTest(new=new), self.assertRaises(ValueError):
                probe_edges(raw.replace(old, new), False)

    def test_variants_checked_against_their_own_hashes(self):
        with TemporaryDirectory() as temp:
            folder = Path(temp)
            rows = {}
            for name in ('release', 'archive'):
                (folder / name).mkdir()
                (folder / name / 'probe.exe').write_bytes(name.encode())
                rows[name] = dict(exe_sha256=sha256(name.encode()).hexdigest())
            data = {'programs': {'probe': rows}}
            check_programs(folder, data)
            (folder / 'archive/probe.exe').write_bytes(b'release')
            with self.assertRaisesRegex(ValueError, 'Changed staged'):
                check_programs(folder, data)

    def test_process_environment_and_log_isolation(self):
        with (TemporaryDirectory() as temp, patch.dict(os.environ, CGPUI_RENDERER='vulkan', CGPUI_EXIT_AFTER_FIRST_FRAME='1'),
              patch('size_tools.svg_native.subprocess.run', return_value=CompletedProcess([], 0)) as run):
            path = Path(temp)
            execute(path / 'probe.exe', path / 'run.txt', ['dx12', 'start'])
            self.assertFalse(any(k.upper().startswith('CGPUI_') for k in run.call_args.kwargs['env']))
            self.assertEqual(run.call_args.kwargs['cwd'], path)
            with self.assertRaises(FileExistsError):
                execute(path / 'probe.exe', path / 'run.txt', [])

    def test_require_opt_in_and_complete_studio_evidence(self):
        with patch.dict(os.environ, CGPUI_TEST_AUDIO='0'), self.assertRaises(ValueError):
            fixtures()
        with TemporaryDirectory() as temp:
            root = Path(temp)
            (root / 'dx12').mkdir()

            def launch(binary, log, args, env, timeout):
                self.assertEqual(env['CGPUI_RENDERER'], 'dx12')
                if binary.stem != STUDIO:
                    self.assertEqual(env['CGPUI_EXIT_AFTER_FIRST_FRAME'], '1')
                else:
                    self.assertNotIn('CGPUI_EXIT_AFTER_FIRST_FRAME', env)
                    log.write_text('incomplete', 'utf-8')
            with patch('size_tools.svg_native.execute', side_effect=launch), self.assertRaisesRegex(ValueError, 'probe'):
                studio_runs(root, 'dx12', {}, dict(adapter='Intel', software=False, scale=1))


if __name__ == '__main__':
    unittest.main()
