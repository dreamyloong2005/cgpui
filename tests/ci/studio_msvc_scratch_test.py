"""Check external B2 trial admission without launching mcpp or following redirects."""
from pathlib import Path
import stat
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import studio_msvc_profiles as cli
from size_tools import studio_msvc_scratch as scratch


class ScratchTests(unittest.TestCase):
    def setUp(self):
        self.base = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.repo = self.base / 'checkout'
        self.external = self.base / 'scratch' / 'build'
        self.external.mkdir(parents=True)

    def trial(self):
        return scratch.scratch_destination(self.repo, self.external, Path('size-01'))

    def test_explicit_switch_reaches_the_source_selector_without_changing_mode(self):
        with patch.object(cli, 'run') as run:
            cli.main(['size-01', '--scratch-build', str(self.external), '--configure-only'])
            self.assertEqual(run.call_args.args, (Path('size-01'),))
            self.assertEqual(run.call_args.kwargs['scratch_build'], self.external)
            self.assertTrue(run.call_args.kwargs['configure'])
            self.assertFalse(run.call_args.kwargs['runtime'])
            cli.main(['build/other'])
            self.assertIsNone(run.call_args.kwargs['scratch_build'])

    def test_nonlocal_or_unknown_drive_never_probes_the_destination(self):
        with patch.object(scratch, '_fixed_drive', return_value=False), patch.object(Path, 'lstat') as probe:
            with self.assertRaisesRegex(ValueError, 'local'):
                self.trial()
            probe.assert_not_called()

    def test_reparse_point_rejected_before_probing_its_children(self):
        original = Path.lstat
        visited = []

        def inspect(path):
            visited.append(path)
            if path == self.external.parent:
                return SimpleNamespace(st_mode=stat.S_IFDIR, st_file_attributes=stat.FILE_ATTRIBUTE_REPARSE_POINT)
            return original(path)

        with patch.object(Path, 'lstat', inspect), self.assertRaisesRegex(ValueError, 'redirect'):
            self.trial()
        self.assertEqual(visited[-1], self.external.parent)
        self.assertNotIn(self.external, visited)

    def test_missing_parent_and_nondirectory_are_not_created_or_replaced(self):
        self.external.rmdir()
        with self.assertRaises(FileNotFoundError):
            self.trial()
        self.assertFalse(self.external.exists())
        self.external.write_bytes(b'keep')
        with self.assertRaisesRegex(ValueError, 'ordinary'):
            self.trial()
        self.assertEqual(self.external.read_bytes(), b'keep')


if __name__ == '__main__':
    unittest.main()
