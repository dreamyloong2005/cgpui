"""R0 artifact selection, portable accounting and progress trace validation."""
import copy
import json
import os
from pathlib import Path
from struct import pack_into
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts' / 'ci'))
import size_report
from size_tools.build import compiler_settings, parse_build
from size_tools.consumers import CONSUMERS, PROBE, select_artifacts, stage
from size_tools.measure import launch, measure
from size_tools.progress import parse_trace
from size_tools.windows import sections


class ConsumerTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()
        self.out = self.root / 'target'
        self.out.mkdir()
        artifacts = []
        for name in (*CONSUMERS, PROBE):
            exe = self.out / (name + '.exe')
            exe.write_bytes(name.encode())
            artifacts.append(dict(name=name, path=str(exe), kind='bin'))
        self.data = dict(status='ok', artifacts=artifacts,
                         configuration=dict(triple='x86_64-pc-windows-msvc',
                                            outputDir=str(self.out), profile='release'))

    def select(self, data):
        return select_artifacts(data, self.out)

    def test_build_stream_and_compiler_identity(self):
        event = json.dumps(dict(kind='mcpp.build', mcpp={'version': '1.2'}, data=self.data))
        status = '{"kind":"mcpp.event"}\n'
        self.assertEqual(parse_build(status + event), ('1.2', self.data))
        for stream in (status, event + '\n' + event, status + 'error'):
            with self.assertRaises(ValueError):
                parse_build(stream)
        source = self.out / 'main.cpp'
        entry = dict(directory=str(self.out), file=source.name,
                     arguments=['cl.exe', '/O2', '/MT', '/DNDEBUG', '-Ilocal-path'])
        self.assertEqual(compiler_settings([entry], source),
                         (Path('cl.exe'), ['/O2', '/MT', '/DNDEBUG']))
        with self.assertRaises(ValueError):
            compiler_settings([entry, entry], source)

    def test_failed_reports_do_not_publish(self):
        with (patch.object(size_report, 'ROOT', self.root),
              patch.object(size_report, 'arguments'),
              patch.object(size_report, 'report', side_effect=ValueError('bad input')),
              patch('builtins.print')):
            self.assertEqual(size_report.main(), 1)
        self.assertEqual(len(list(self.root.rglob('failed.txt'))), 1)
        self.assertFalse(list(self.root.rglob('report.json')))

    def test_smoke_flag_is_not_inherited_by_probe(self):
        files = self.select(self.data)
        with (patch.dict(os.environ, CGPUI_EXIT_AFTER_FIRST_FRAME='1', CGPUI_DEMO_SMOKE_FLOW='1'),
              patch('size_tools.measure.subprocess.run') as run):
            run.return_value.returncode = 0
            launch(files['lab_empty'], 'dx12', self.root)
            env = run.call_args.kwargs['env']
            self.assertEqual(env['CGPUI_EXIT_AFTER_FIRST_FRAME'], '1')
            self.assertNotIn('CGPUI_DEMO_SMOKE_FLOW', env)
            launch(files[PROBE], 'dx12', self.root, (2, 10))
            self.assertNotIn('CGPUI_EXIT_AFTER_FIRST_FRAME', run.call_args.kwargs['env'])
            self.assertEqual(run.call_args.kwargs['cwd'], self.out)
            run.return_value.returncode = 2
            with self.assertRaisesRegex(ValueError, 'exited with 2'):
                launch(files['lab_button'], 'dx12', self.root)

    def test_backends_share_one_probe_and_keep_independent_traces(self):
        def sample(executable, backend, log_dir, args=()):
            if not args:
                return b''
            self.assertEqual(executable, self.root / files[PROBE].name)
            trace = '\n'.join(TraceTests.trace).replace('dx12', backend)
            return trace.encode()
        files = self.select(self.data)
        staged = {name: files[name] for name in CONSUMERS}
        with (patch('size_tools.measure.launch', side_effect=sample),
              patch('builtins.print')):
            results = measure(self.root, staged, files[PROBE], ['dx12', 'vulkan'], 1, 3, 2)
        for key in ('dx12', 'vulkan'):
            case = results['backends'][key]
            self.assertEqual(case['smoke_passed'], list(CONSUMERS))
            self.assertEqual(len(case['progress']), 2)
            for row in case['progress']:
                self.assertEqual(row['backend'], key)
                self.assertTrue((self.root / row['trace']).is_file())
        self.assertEqual(len(list(self.root.rglob('progress.txt'))), 4)

    def test_exact_consumer_set(self):
        files = self.select(self.data)
        self.assertEqual(set(files), {'lab_empty', 'lab_button', 'component_lab',
                                     'hello_window', 'example_workbench', 'lab_progress_probe'})
        self.assertNotIn(PROBE, CONSUMERS)
        for mode in ('missing', 'duplicate', 'wrong_kind', 'escape', 'debug', 'wrong_name', 'failed'):
            with self.subTest(mode=mode):
                data = copy.deepcopy(self.data)
                items = data['artifacts']
                if mode == 'missing':
                    items.pop()
                elif mode == 'duplicate':
                    items.append(items[0])
                elif mode == 'wrong_kind':
                    items[0]['kind'] = 'static'
                elif mode == 'escape':
                    outside = self.root / 'lab_empty.exe'
                    outside.write_bytes(b'not this build')
                    items[0]['path'] = str(outside)
                elif mode == 'debug':
                    data['configuration']['profile'] = 'dev'
                elif mode == 'wrong_name':
                    items[0]['path'] = items[1]['path']
                else:
                    data['status'] = 'error'
                with self.assertRaises(ValueError):
                    self.select(data)

    def test_accounting_uses_only_staged_files(self):
        binary = self.select(self.data)['lab_empty']
        (self.out / 'unrelated.pdb').write_bytes(b'ignored')
        reports = []
        for run in ('first', 'second'):
            dest = self.root / run
            dest.mkdir()
            _, info = stage(binary, dest)
            reports.append(info)
            self.assertEqual(info['exe_bytes'], len(b'lab_empty'))
            self.assertEqual(info['staged_bytes'], len(b'lab_empty'))
            with ZipFile(dest / 'lab_empty.zip') as archive:
                self.assertEqual(archive.namelist(), ['lab_empty.exe'])
                self.assertEqual(archive.read('lab_empty.exe'), b'lab_empty')
        self.assertEqual(reports[0], reports[1])
        json.dumps(reports)


class SectionTests(unittest.TestCase):
    def test_pe_file_size_is_not_virtual_size(self):
        pe = bytearray(1024)
        pe[:2] = b'MZ'
        pack_into('<I', pe, 60, 64)
        pe[64:68] = b'PE\0\0'
        pack_into('<H', pe, 70, 2)
        pack_into('<H', pe, 84, 240)
        pack_into('<8sIIII', pe, 328, b'.text', 375, 4096, 512, 512)
        pack_into('<8sIIII', pe, 368, b'.bss', 300, 8192, 0, 0)
        self.assertEqual(sections(pe), [
            dict(name='.text', file_bytes=512, virtual_bytes=375),
            dict(name='.bss', file_bytes=0, virtual_bytes=300)])
        for bad in (b'MZ', pe[:67], pe[:367], pe[:-1]):
            with self.assertRaises(ValueError):
                sections(bad)


class TraceTests(unittest.TestCase):
    header = 'progress-v1 dx12 0 32902 72 400 240 1.5\tTest adapter'
    trace = [header, '100 66 720 10 25', '145 40 200 10 75',
             '155 2 90 10 25', '185 3 80 10 75', '205 4 85 10 25']

    def test_first_present_and_warmup_are_not_steady_state(self):
        result = parse_trace('\n'.join(self.trace), 'dx12', 1, 3)
        self.assertEqual(result['first_present_ns'], 100)
        self.assertEqual(result['interval_ns']['p50'], 20)
        self.assertEqual(result['interval_ns']['p95'], 30)
        self.assertEqual(result['new_calls']['p50'], 3)
        self.assertEqual(result['new_bytes']['p95'], 90)
        self.assertEqual(result['screen']['scale'], 1.5)
        self.assertIsNone(result['renderer'])
        self.assertEqual(result['adapter_name'], 'Test adapter')

    def test_renderer_metrics_are_optional_but_consistent(self):
        lines = [self.header] + [line + ' 900 200 1024 4' for line in self.trace[1:]]
        metrics = parse_trace('\n'.join(lines), 'dx12', 1, 3)['renderer']
        self.assertEqual(metrics['queue_submission_ns']['p50'], 200)
        self.assertEqual(metrics['glyph_image_upload_bytes']['p95'], 1024)
        self.assertEqual(metrics['steady_upload_total_bytes'], 3072)
        self.assertEqual(metrics['steady_frames_with_upload'], 3)
        lines[-1] = self.trace[-1]
        with self.assertRaises(ValueError):
            parse_trace('\n'.join(lines), 'dx12', 1, 3)

    def test_reject_partial_mixed_or_corrupt_samples(self):
        for index, line in [(0, self.header.replace('dx12', 'vulkan')),
                           (0, self.header.replace('1.5', 'nan')),
                           (0, self.header.replace('400', '401')),
                           (2, '145 2 90 10 25'), (2, '155 2 90 10 75'),
                           (2, '155 -2 90 10 25'), (2, '155 2 90 0 25'),
                           (4, '')]:
            lines = self.trace.copy()
            lines[index] = line
            with self.subTest(line=line), self.assertRaises(ValueError):
                parse_trace('\n'.join(lines), 'dx12', 1, 3)


if __name__ == '__main__':
    unittest.main()
