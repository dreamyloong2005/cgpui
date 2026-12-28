"""Retry only a possible first failure of the registered state-only case."""
from copy import deepcopy
import json
import unittest

from preview_rollback_fixture_test import RollbackFixture, receipts
import preview_session


class HistoryTests(RollbackFixture):
    def reject(self, path, report):
        (path / 'report.json').write_text(json.dumps(report), encoding='utf-8')
        self.build.reset_mock()
        self.transport.reset_mock()
        self.child.exchange.side_effect = receipts(32)
        with self.assertRaises(SystemExit):
            preview_session.main(self.args + ['--retry-rollback', path.name])
        self.build.assert_not_called()
        self.transport.assert_not_called()

    def test_successful_prefix_cannot_contradict_either_window(self):
        rows = receipts()
        rows[-1] = TimeoutError()
        path, failed = self.attempt(rows)
        for n, key, value in [
                (1, 'frames', dict(a=4, b=6, c=1)), (2, 'percent', 75), (3, 'percent', 25),
                (4, 'percent', 75), (5, 'percent', 25), (5, 'root', False), (6, 'resource', 'restore-defaults'),
                (7, 'resource', 'fine-adjust-width128'), (8, 'frames', dict(a=10, b=9)),
                (9, 'percent', 0), (10, 'slider', [100, 148, 200, 24]), (11, 'bar', None),
                (12, 'frame', 2**64), (13, 'percent', 75), (14, 'root', 1), (15, 'revision', 6),
                (16, 'percent', 25), (17, 'percent', 75), (18, 'slider', [136, 158, 128, 24]),
                (19, 'bar', [150, 96, 101, 20]), (20, 'focused', False), (21, 'percent', 75),
                (22, 'frames', dict(a=12, b=13))]:
            with self.subTest(n=n, key=key):
                changed = deepcopy(failed)
                row = changed['steps'][n-1]
                row.get('tree', row)[key] = value
                self.reject(path, changed)

    def test_correct_receipt_cannot_be_relabelled_as_the_failure(self):
        path, bad = self.attempt(receipts(), 1, '--check-rollback', '50')
        for n, failure in [(1, 'session-error'), (2, 'layout'), (4, 'unconfirmed-dispatch'),
                           (6, 'reload-not-confirmed'), (7, 'stale-frame'), (8, 'unexpected-acceptance'),
                           (8, 'missing-diagnostic'), (8, 'wrong-revision'), (8, 'rejected'), (8, 'deadline'),
                           (9, 'wrong-revision'), (10, 'slider-state'), (11, 'layout')]:
            with self.subTest(n=n, failure=failure):
                self.reject(path, bad | dict(steps=bad['steps'][:n], failure=failure))
        for patch in [dict(revision=True), dict(diagnostic=dict(line=1, column=False)), dict(status='ok')]:
            self.reject(path, bad | dict(steps=bad['steps'][:7] + [bad['steps'][7] | patch],
                                         failure='missing-diagnostic'))
        first = deepcopy(bad['steps'][:4])
        del first[-1]['tree'], first[-1]['event']
        self.reject(path, bad | dict(steps=first, failure='unconfirmed-dispatch'))

    def test_first_assertion_wins_even_when_geometry_and_exit_also_fail(self):
        rows = receipts()
        rows[10] = rows[10][0].replace('136,158,128', '100,148,200'), b''
        self.child.finish.side_effect = RuntimeError()
        path, bad = self.attempt(rows, 1, '--check-rollback', '50')
        self.assertEqual((bad['failure'], bad['interruption']), ('step-mismatch', 'session-error'))
        self.child.finish.side_effect = None
        _, retry = self.attempt(receipts(32), 1, '--retry-rollback', path.name)
        self.assertEqual(retry['failure'], 'step-mismatch')

    def test_early_stops_without_a_tree_or_dispatch(self):
        for n, text, reason in [(4, 'unhandled', 'unhandled'), (6, 'rejected revision=0 line=1 column=1', 'rejected'),
                                (8, 'busy', 'busy'), (9, 'stale', 'stale'), (22, 'device', 'device')]:
            with self.subTest(n=n, reason=reason):
                rows = receipts()
                prefix = rows[n-1][0].split(' ok ')[0].split(' rejected ')[0]
                rows[n-1] = f'{prefix} {text} 0', b''
                path, failed = self.attempt(rows)
                self.assertEqual(failed['failure'], reason)
                self.reject(path, failed | dict(failure='timeout'))
                (path / 'report.json').write_text(json.dumps(failed), encoding='utf-8')
                self.attempt(receipts(32), 0, '--retry-rollback', path.name)

    def test_interruption_at_any_request_or_only_after_all_confirmed_receipts(self):
        for n in range(2, 24):
            with self.subTest(n=n):
                rows = receipts()
                if n == 23:
                    self.child.finish.side_effect = TimeoutError()
                else:
                    rows[n-1] = TimeoutError()
                path, bad = self.attempt(rows)
                self.assertEqual(bad['failure'], 'deadline')
                self.child.finish.side_effect = None
                _, retry = self.attempt(receipts(32), 0, '--retry-rollback', path.name)
                self.assertEqual(retry['retry_of']['failure'], 'deadline')


if __name__ == '__main__':
    unittest.main()
