"""Exercise Studio scenario sampling with fixture logs and actual resource inventory."""
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_elf_runtime_test import SCENARIO

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools.studio_elf_scenarios import measure, stages

DEVICE = dict(adapter='llvmpipe', software=True, scale=1.0)


class ScenarioTests(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.pdf = self.root / 'sample.pdf'
        self.pdf.write_bytes(b'%PDF-1.4\nsample')
        self.lib = self.root / 'pdfium.so'
        self.lib.write_bytes(b'\x7fELF\x02\x01\x01' + bytes(9) + b'\x03\x00\x3e\x00provider')
        self.drivers = {}
        for name in ('release', 'gc'):
            exe = self.root / name / 'lab_studio_probe'
            exe.parent.mkdir()
            exe.write_bytes(name.encode())
            self.drivers[name] = exe, sha256(name.encode()).hexdigest()

    def trial(self, name='trial', count=1):
        return measure(self.drivers, self.root / name, 'x11', count, self.lib, self.pdf, DEVICE)

    def test_changed_package_inputs_before_first_scenario(self):
        with patch('subprocess.run') as run, self.assertRaisesRegex(ValueError, 'assessed package'):
            measure(self.drivers, self.root / 'trial', 'x11', 1, self.lib, self.pdf, DEVICE, expected={})
        run.assert_not_called()

    def test_separate_injected_intervals_first_frame_and_readback(self):
        order = []

        def run(args, *, cwd, env, stdout, stderr, timeout):
            self.assertEqual(args, [self.drivers[cwd.name][0], 'vulkan', '--system', 'x11'])
            self.assertEqual(env['CGPUI_PDFIUM'], str(self.lib))
            self.assertEqual(env['CGPUI_PDF_FIXTURE'], str(self.pdf))
            for key in ('CGPUI_EXIT_AFTER_FIRST_FRAME', 'CGPUI_STUDIO_FIRST_FRAME'):
                self.assertNotIn(key, env)
            first = 999 if len(order) < 2 else (90 if len(order) < 4 else 110)
            text = SCENARIO.replace('first_data_ms=99', f'first_data_ms={first}')
            if cwd.name == 'gc':
                text = text.replace('field_ready_ms=30', 'field_ready_ms=31.55')
            pdf = '0.105' if cwd.name == 'gc' else '0.1'
            text = text.replace('first_pdf_ms=10', f'slow_frame=7 total_ms=2345\nfirst_pdf_ms={pdf}')
            stdout.write((text + 'total_ms=9999 frame_p95_ms=300\n').encode())
            order.append(cwd.name)
            return subprocess.CompletedProcess(args, 0)

        with (patch.dict(os.environ, CGPUI_EXIT_AFTER_FIRST_FRAME='1', CGPUI_STUDIO_FIRST_FRAME='1'),
              patch('subprocess.run', side_effect=run)):
            result = self.trial(count=2)
        self.assertEqual(order, ['release', 'gc', 'release', 'gc', 'gc', 'release'])
        self.assertTrue(result['short_run'])
        self.assertEqual(result['device'], DEVICE)
        self.assertEqual(result['resources']['totals']['present'], 2)
        self.assertEqual(result['review'], ['gc.field_ready_ms'])
        stats = result['variants']['gc']
        self.assertEqual(stats['first_pdf_ms']['p95_delta_pct'], 5)
        self.assertEqual(stats['first_data_ms'], dict(p50=90, p95=110, p99=110, mad_ms=10,
                                                      p95_delta_ms=0, p95_delta_pct=0))
        for row in result['runs']:
            self.assertEqual(set(row), {'variant', 'round', 'log', 'first_data_ms', 'first_pdf_ms', 'field_ready_ms'})
            self.assertTrue((self.root / 'trial' / row['log']).is_file())
        json.dumps(result, allow_nan=False)

    def test_reject_duplicate_misordered_nonfinite_and_post_capture_timings(self):
        for bad in ['-2', '0', '+1', '1.', 'nan', '1e400', '9a', '1_2', '90000', '7ms', '1e-500']:
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                stages(SCENARIO.replace('first_data_ms=99', f'first_data_ms={bad}'))
        for text in (SCENARIO + 'first_pdf_ms=2', SCENARIO.replace('first_pdf_ms=10', ''),
                     SCENARIO.replace('field_ready_ms=30', '') + 'field_ready_ms=45',
                     SCENARIO.replace('first_pdf_ms=10', '').replace('marker_pixels', 'first_pdf_ms=2 marker_pixels'),
                     SCENARIO.replace('marker_pixels', 'missing')):
            with self.assertRaises(ValueError):
                stages(text)

    def test_reject_device_change_and_incomplete_injection(self):
        for i, (a, b) in enumerate([('llvmpipe', 'another'), ('software=1', 'software=0'),
                                    ('scale=1', 'scale=2'), ('map=ok', 'map=failed'), ('x11', 'wayland')]):
            def run(args, **kw):
                kw['stdout'].write(SCENARIO.replace(a, b).encode())
                return subprocess.CompletedProcess(args, 0)
            with self.subTest(a=a), patch('subprocess.run', side_effect=run), self.assertRaises(ValueError):
                self.trial(f'device-{i}')

    def test_reject_changed_resources_or_driver(self):
        for i, path in enumerate([self.lib, self.pdf, self.drivers['release'][0]]):
            def run(args, **kw):
                path.write_bytes(path.read_bytes() + b'!')
                kw['stdout'].write(SCENARIO.encode())
                return subprocess.CompletedProcess(args, 0)
            with self.subTest(path=path), patch('subprocess.run', side_effect=run), self.assertRaises(ValueError):
                self.trial(f'changed-{i}')
        with patch('subprocess.run') as run, self.assertRaises(ValueError):
            self.trial()
        run.assert_not_called()
