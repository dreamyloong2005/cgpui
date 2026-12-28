"""Synthetic positive/negative byte-marker inventories; no native execution."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import check_preview_experiments as check


class ExperimentPayloads(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.bin = self.root / 'bin'

    def stage(self, platform='linux'):
        suffix = '.exe' if platform == 'windows' else ''
        files = {name + suffix: markers for name, markers in check.PROGRAMS.items()}
        files['progress-logic/' + check.MODULES[platform]] = check.OPERATION
        for relative, markers in files.items():
            path = self.bin / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'fixture\0' + b'\0'.join(markers))

    def test_baseline(self):
        for platform in check.MODULES:
            self.stage(platform)
            self.assertEqual(len(check.inventory(self.root, platform)), 9)

    def test_leaks(self):
        for name in ('inspector/lab_preview', 'example-inspection/lab_inspection', 'component-lab/lab_empty'):
            for marker in check.EDITOR + check.GRID + check.FLEX + check.OPERATION:
                self.stage()
                (self.bin / name).write_bytes(marker)
                with self.assertRaisesRegex(ValueError, name):
                    check.inventory(self.root, 'linux')

    def test_grid_is_local_to_inspector(self):
        for platform in check.MODULES:
            suffix = '.exe' if platform == 'windows' else ''
            for name in ('inspector/lab_preview', 'example-inspection/lab_inspection', 'component-lab/lab_empty'):
                self.stage(platform)
                (self.bin / (name + suffix)).write_bytes(b'Select a grid to inspect tracks.')
                with self.assertRaisesRegex(ValueError, name):
                    check.inventory(self.root, platform)
            self.stage(platform)
            (self.bin / ('inspector/lab_inspector' + suffix)).write_bytes(b'\0'.join(check.EDITOR))
            with self.assertRaisesRegex(ValueError, 'lab_inspector'):
                check.inventory(self.root, platform)

    def test_flex_positive_controls(self):
        inspector = Path(__file__).resolve().parents[2] / 'examples' / 'inspector'
        files = ('panel_grid.cpp', 'grid_smoke.cpp', 'panel_flex.cpp', 'panel_paint.cpp', 'flex_smoke.cpp')
        for marker, file in zip(check.GRID + check.FLEX, files, strict=True):
            self.assertIn(b'"' + marker + b'"', (inspector / file).read_bytes())
            for platform in check.MODULES:
                self.stage(platform)
                path = self.bin / ('inspector/lab_inspector' + ('.exe' if platform == 'windows' else ''))
                path.write_bytes(path.read_bytes().replace(marker, b''))
                with self.assertRaisesRegex(ValueError, 'lab_inspector'):
                    check.inventory(self.root, platform)

    def test_missing_positive_control(self):
        self.stage()
        (self.bin / 'inspector/lab_inspector').write_bytes(check.EDITOR[0])
        with self.assertRaisesRegex(ValueError, 'lab_inspector'):
            check.inventory(self.root, 'linux')

    def test_staged_but_not_linked(self):
        self.stage('windows')
        (self.bin / 'component-lab/lab_progress_v2.dll').write_bytes(b'fixture')
        with self.assertRaisesRegex(ValueError, 'Unexpected fixture'):
            check.inventory(self.root, 'windows')

    def test_missing_or_empty_artifacts(self):
        with self.assertRaises(FileNotFoundError):
            check.inventory(self.root, 'linux')
        self.stage()
        (self.bin / 'component-lab/lab_empty').write_bytes(b'')
        with self.assertRaisesRegex(ValueError, 'Empty artifact'):
            check.inventory(self.root, 'linux')


if __name__ == '__main__':
    unittest.main()
