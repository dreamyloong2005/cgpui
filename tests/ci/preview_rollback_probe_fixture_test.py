"""Exercise the independent native-run oracle using only scripted CG1 receipts."""
from copy import deepcopy
import json
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from preview_rollback_fixture_test import RollbackFixture, receipts
import preview_rollback_probe as probe


class ProbeTests(RollbackFixture):
    def setUp(self):
        super().setUp()
        self.build.return_value = ('preview', dict(sha256='1' * 64, triple='x86_64-pc-linux-gnu', mcpp='2026.12.13.2'))
        self.normal, self.good = self.attempt(receipts(), 0)

    def test_bad_metadata_and_receipts_do_not_pass(self):
        for section, patch_fields in [
                ('recipe', {'resource_sha256': '0' * 64}), ('recipe', {'seed': False}),
                ('recipe', {'theme': 'default'}), ('recipe', {'font_sha256': '0' * 64}),
                ('recipe', {'oracle': 'other'}), ('recipe', {'system': 'wayland'}),
                ('build', {'sha256': 'bad'}), ('group', {'device': {}})]:
            changed = self.good | {section: self.good[section] | patch_fields}
            with self.subTest(section=section, fields=patch_fields), self.assertRaises(RuntimeError):
                probe.check(changed, 0)
        for device in [dict(software=1), dict(adapter_sha256='invalid')]:
            changed = deepcopy(self.good)
            changed['group']['device'].update(device)
            with self.subTest(device=device), self.assertRaises(RuntimeError):
                probe.check(changed, 0)
        for dpi in [True, 0.0, -1.0, 17.0]:
            changed = deepcopy(self.good)
            changed['group']['a']['dpi'] = dpi
            for step in changed['steps']:
                if step['window'] == 'a' and 'tree' in step:
                    step['tree']['dpi'] = dpi
            with self.subTest(dpi=dpi), self.assertRaises(RuntimeError):
                probe.check(changed, 0)
        for i, fields in [(6, dict(revision=6.0)), (8, dict(resource='restore-defaults')),
                          (11, dict(expected_percent=70.0)), (8, dict(frames=dict(a=7, b=8))),
                          (2, dict(tree=self.good['steps'][1]['tree'] | dict(root=False)))]:
            changed = deepcopy(self.good)
            changed['steps'][i - 1].update(fields)
            with self.subTest(i=i), self.assertRaises(RuntimeError):
                probe.check(changed, 0)

    def test_three_process_probe_rejects_changed_build_or_false_retry_identity(self):
        first, _ = self.attempt(receipts(), 1, '--check-rollback', '50')
        new, retry = self.attempt(receipts(32, 50), 1, '--retry-rollback', first.name)
        self.enterContext(patch.object(probe, 'ROOT', self.root))
        launch = self.enterContext(patch.object(probe.subprocess, 'run'))

        def verify():
            launch.side_effect = [SimpleNamespace(returncode=code, stdout=f'Preview report: {path}\n')
                                  for path, code in [(self.normal, 0), (first, 1), (new, 1)]]
            probe.run('x11', 'vulkan', 1)

        verify()
        for section, fields in [
                ('build', dict(sha256='2' * 64)), ('build', dict(mcpp='2026.12.15.1')),
                ('build', dict(triple='x86_64-pc-windows-msvc')), ('retry_of', dict(same_build=False)),
                ('retry_of', dict(same_build=1)), ('retry_of', dict(outcome='passed')),
                ('retry_of', dict(failure='deadline')), ('retry_of', dict(run_id=self.normal.name)),
                ('retry_of', dict(report_sha256='0' * 64))]:
            changed = retry | {section: retry[section] | fields}
            (new / 'report.json').write_text(json.dumps(changed), encoding='utf-8')
            with self.subTest(section=section, fields=fields), self.assertRaises(RuntimeError):
                verify()
        (new / 'report.json').write_text(json.dumps(retry), encoding='utf-8')
        self.good['build']['sha256'] = '2' * 64
        (self.normal / 'report.json').write_text(json.dumps(self.good), encoding='utf-8')
        with self.assertRaises(RuntimeError):
            verify()

    def test_clean_session_has_no_interruption_and_counters_are_bounded(self):
        changed = deepcopy(self.good)
        changed['steps'][-1]['frames']['a'] = 2**64
        with self.assertRaises(RuntimeError):
            probe.check(changed, 0)
        changed = deepcopy(self.good)
        changed['steps'][-2]['event']['sequence'] = 2**64
        with self.assertRaises(RuntimeError):
            probe.check(changed, 0)
        with self.assertRaises(RuntimeError):
            probe.check(self.good | dict(interruption='deadline'), 0)


if __name__ == '__main__':
    unittest.main()
