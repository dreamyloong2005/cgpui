"""Test the opt-in probe without compiling or loading a graphics driver."""
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import tomllib
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import preview_session  # install the same support paths as measure_preview_reload
from preview_reload_trace import Request, join
from preview_submit_probe import SITES, instrument


class SubmitProbe(unittest.TestCase):
    def setUp(self):
        self.work = Path(self.enterContext(TemporaryDirectory(prefix='trial with spaces '))).resolve()
        self.directory = self.work / 'output'
        self.app = self.work / 'examples/inspector'
        self.app.mkdir(parents=True)
        self.manifest = self.app / 'mcpp.toml'
        self.manifest.write_text('[build]\ninclude_dirs = ["public"]\n', 'utf-8')
        self.rsp = self.work / 'deps.rsp'
        self.other = f'"{self.directory.as_posix()}/obj/other.o"\n'

    def line(self, backend, ext):
        return (f'"{self.directory.as_posix()}/obj/cgpui_renderer-{backend}/123abcde/'
                f'__ws/src/renderer/{backend}/{backend}_frame_submission.{ext}"\n')

    def check_backend(self, platform, backend, ext, cpu=False):
        self.rsp.write_text(self.other + self.line(backend, ext), 'utf-8')
        original = (preview_session.ROOT / 'src/renderer' / backend / (backend + '_frame_submission.cpp'))
        previous = original.read_bytes()
        with patch.object(sys, 'platform', platform), patch.dict(os.environ):
            os.environ.pop('VULKAN_SDK', None)
            instrument(self.work, self.directory, backend, thread_cpu=cpu)
        self.assertEqual(previous, original.read_bytes())
        self.assertEqual(self.rsp.read_text('utf-8'), self.other)
        self.assertEqual(tomllib.loads(self.manifest.read_text('utf-8'))['build']['sources'], ['submit.cpp'])
        source = (self.app / 'submit.cpp').read_text('utf-8')
        self.assertEqual(source.count('submit_trace::Scope'), 1)
        self.assertEqual(source.count(SITES[backend]), 1)
        self.assertIn('submit_trace::Scope clock; ' + SITES[backend], source)
        header = (self.app / 'preview_submit_trace.hpp').read_text('utf-8')
        self.assertEqual(header.startswith('#define CGPUI_PREVIEW_THREAD_CPU 1\n'), cpu)
        self.assertEqual((self.app / 'preview_submit_cpu.hpp').is_file(), cpu)

    def test_thread_cpu_definition_is_shared_by_both_sources(self):
        self.check_backend('linux', 'vulkan', 'o', True)

    def test_primary_dx12_only_not_verifier_tail(self):
        self.check_backend('win32', 'dx12', 'obj')

    def test_vulkan_only_not_keyed_mutex(self):
        self.check_backend('linux', 'vulkan', 'o')

    def test_refuse_missing_duplicate_wrong_owner_or_unrelated_source(self):
        line = self.line('vulkan', 'o')
        with patch.object(sys, 'platform', 'linux'):
            for bad in ('', line * 2, line.replace('renderer-vulkan', 'other'), line.strip('"\n')):
                self.rsp.write_text(self.other + bad, 'utf-8')
                self.assertRaises(ValueError, instrument, self.work, self.directory, 'vulkan')
                self.assertEqual(self.rsp.read_text('utf-8'), self.other + bad)
            self.assertRaises(ValueError, instrument, self.work, self.directory, 'other')
            self.assertRaises(ValueError, instrument, self.work, self.directory, 'dx12')
        self.assertFalse((self.app / 'submit.cpp').exists())

    def test_require_positive_submit_time_inside_each_queue_stage(self):
        frame = '1 20 12 1 1 1 1 7 1'
        empty = '0 0 0 0 0 0 0 0 0'
        line = f'2 1 32 32 {frame} {empty}'
        requests = [Request(2, 'act', 'a', 50)]
        row, = join(line + ' 7 0', requests, native_submit=True)
        self.assertEqual(row['frames']['a']['native_submit_ns'], 7)
        for suffix in ('', ' 0 0', ' 8 0', ' 7 1', ' 7 0 0'):
            self.assertRaises(ValueError, join, line + suffix, requests, native_submit=True)
        self.assertRaises(ValueError, join, line + ' 7 0', requests)


if __name__ == '__main__':
    unittest.main()
