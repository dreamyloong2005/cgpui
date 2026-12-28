"""CG1 transaction regression without a window, image grant or editable content."""
import json
import unittest

from preview_replay_fixture_test import FRAME, WINDOWS, PreviewFixture, script
from preview_rollback_probe import check
import preview_session


def receipts(base=12, delta=0):
    a, b = f'{base} 3', f'{base+3} 7'
    rows = []

    def add(target, fields):
        rows.append((f'CG1 {len(rows)+1} {target} {fields} 0', b''))

    def windows(x, y):
        add('0 0', WINDOWS.replace('12,3,4 b=15,7,6', f'{base},3,{x+delta} b={base+3},7,{y+delta}'))

    def frame(target, n, value, rev, act=False):
        data = FRAME.replace('frame=5', f'frame={n+delta}').replace('percent=25', f'percent={value}')
        data = data.replace('revision=0', f'revision={rev}').replace('focused=0', f'focused={int(bool(act or rev))}')
        if rev == 6:
            data = data.replace('100,148,200', '136,158,128')
        add(target, data + (f' dispatch={len(rows)+17}' if act else ''))

    windows(4, 6)
    frame(a, 4, 25, 0)
    frame(b, 6, 75, 0)
    frame(b, 7, 25, 0, True)
    frame(a, 5, 75, 0, True)
    for rev, x, y, step in [(6, 6, 8, 5), (15, 10, 11, 50)]:
        add(a, f'ok revision={rev} frame={x+delta} other={y+delta}')
        if rev == 6:
            x += 1
            add(a, f'ok revision=6 frame={x+delta} other={y+delta}')
            add(a, 'rejected revision=6 line=1 column=116')
        frame(a, x, 75, rev)
        frame(b, y, 25, rev)
        frame(a, x+1, 75-step, rev, True)
        frame(a, x+2, 75, rev, True)
        frame(b, y+1, 25+step, rev, True)
        frame(b, y+2, 25, rev, True)
    windows(12, 13)
    return rows


class RollbackFixture(PreviewFixture):
    def attempt(self, rows, code=1, *options):
        before = set(self.root.rglob('report.json'))
        self.child.exchange.reset_mock()
        self.child.exchange.side_effect = rows
        self.assertEqual(preview_session.main(self.args + list(options or ['--check-rollback'])), code)
        path, = set(self.root.rglob('report.json')) - before
        self.assertFalse(self.transport.call_args.kwargs['capture'])
        self.assertEqual({p.name for p in path.parent.iterdir()}, {'report.json', 'index.html'})
        self.assertFalse(any(' capture' in c.args[0] for c in self.child.exchange.call_args_list))
        return path.parent, json.loads(path.read_bytes())


class RollbackTests(RollbackFixture):
    def test_reject_then_restore_uses_the_live_action_and_never_reads_pixels(self):
        root, report = self.attempt(receipts(), 0)
        check(report, 0)
        self.assertEqual(report['steps'][7]['diagnostic'], dict(line=1, column=116))
        self.assertEqual(report['steps'][5]['frames'], dict(a=6, b=8))
        self.assertEqual(report['steps'][6]['frames'], dict(a=7, b=8))
        lines = [c.args[0] for c in self.child.exchange.call_args_list]
        patches = [json.loads(s.split(' reload ')[1]) for s in lines if ' reload ' in s]
        self.assertEqual(patches[0], patches[1])
        self.assertEqual(patches[0]['layout']['demo/slider']['action'], 'fine-adjust')
        self.assertEqual(patches[2]['parameters']['fill'], 'oops')
        self.assertEqual(patches[3], dict(schema=1, scene='progress'))
        view = (root / 'index.html').read_text('utf-8')
        self.assertIn('1:116', view)
        self.assertNotIn('<img', view)

    def test_negative_control_and_fresh_retry_change_only_the_assertion(self):
        old, bad = self.attempt(receipts(), 1, '--check-rollback', '50')
        original = {p: p.read_bytes() for p in old.iterdir()}
        self.assertEqual((bad['failure'], len(bad['steps'])), ('step-mismatch', 11))
        last = bad['steps'][-1]
        self.assertEqual((last['expected_percent'], last['tree']['percent']), (25, 70))
        new, again = self.attempt(receipts(32, 50), 1, '--retry-rollback', old.name)
        check(bad, 1)
        check(again, 1)
        self.assertNotEqual(old, new)
        self.assertEqual(again['retry_of']['run_id'], old.name)
        self.assertEqual(again['recipe'], bad['recipe'])
        self.assertEqual(again['failure'], 'step-mismatch')
        self.assertEqual(self.child.exchange.call_args_list[-1].args[0], 'CG1 11 3000 32 3 act demo/slider left trace')
        self.assertEqual(original, {p: p.read_bytes() for p in old.iterdir()})

    def test_unconfirmed_rejection_does_not_repeat_or_inherit_the_old_request(self):
        rows = receipts()
        rows[7] = TimeoutError('private')
        path, first = self.attempt(rows)
        self.assertEqual((first['failure'], first['steps'][-1]['status']), ('deadline', 'unconfirmed'))
        self.assertEqual(self.child.exchange.call_count, 8)
        self.child.finish.assert_not_called()
        first['steps'][-1]['argument'] = 'private'
        first['timeout_ms'] = 100
        (path / 'report.json').write_text(json.dumps(first), 'utf-8')
        changed = receipts()
        changed[2] = changed[2][0].replace('dpi=1.25', 'dpi=2'), b''
        _, mismatch = self.attempt(changed, 1, '--retry-rollback', path.name)
        self.assertEqual((mismatch['outcome'], mismatch['failure']), ('unverified', 'different-group'))
        _, again = self.attempt(receipts(32), 0, '--retry-rollback', path.name)
        check(again, 0)
        self.assertEqual(again['retry_of']['failure'], 'deadline')
        self.assertNotIn('private', str(again) + str(self.child.exchange.call_args_list))
        self.assertIn('CG1 8 3000 32 3 reload ', self.child.exchange.call_args_list[7].args[0])

    def test_first_bad_receipt_stops_including_duplicate_rejection_and_reset(self):
        for n, source, replacement, reason in [
                (6, 'other=8', 'other=7', 'reload-not-confirmed'),
                (7, 'revision=6', 'revision=7', 'reload-not-confirmed'),
                (7, 'frame=7', 'frame=5', 'reload-not-confirmed'),
                (8, 'rejected revision=6 line=1 column=116', 'ok revision=8 frame=8 other=9', 'unexpected-acceptance'),
                (8, 'revision=6', 'revision=7', 'wrong-revision'),
                (8, 'column=116', 'column=0', 'missing-diagnostic'),
                (8, 'column=116', 'column=84', 'missing-diagnostic'),
                (8, 'line=1', 'line=1 text=private', 'invalid-receipt'),
                (9, 'frame=7', 'frame=6', 'stale-frame'),
                (10, 'focused=1', 'focused=0', 'slider-state'),
                (11, 'dispatch=27', 'dispatch=21', 'unconfirmed-dispatch'),
                (13, 'percent=30', 'percent=75', 'step-mismatch'),
                (15, 'other=11', 'other=10', 'reload-not-confirmed'),
                (16, '100,148,200', '136,158,128', 'layout'),
                (17, 'revision=15', 'revision=6', 'wrong-revision'),
                (20, 'percent=75', 'percent=30', 'step-mismatch'),
                (22, '15,7,13', '15,7,12', 'stale-frame')]:
            with self.subTest(n=n, reason=reason):
                rows = receipts()
                self.assertIn(source, rows[n-1][0])
                rows[n-1] = rows[n-1][0].replace(source, replacement), b''
                path, failed = self.attempt(rows)
                self.assertEqual((failed['failure'], self.child.exchange.call_count), (reason, n))
                self.assertNotIn('private', str(failed) + (path / 'index.html').read_text('utf-8'))
                _, retry = self.attempt(receipts(32), 0, '--retry-rollback', path.name)
                self.assertEqual(retry['retry_of']['failure'], reason)

    def test_grants_and_history_are_not_interchangeable(self):
        bar, _ = self.run_case(script(broken=True))
        path, bad = self.attempt(receipts(), 1, '--check-rollback', '50')
        self.build.reset_mock()
        self.transport.reset_mock()
        last = bad['steps'][-1]
        invalid = [dict(tree=last['tree'] | patch) for patch in (
            dict(frame=7), dict(revision=0), dict(percent=None), dict(percent=True), dict(focused=False))]
        invalid += [dict(event=None), dict(event=last['event'] | dict(sequence=21)), dict(direction='right')]
        for update in invalid:
            steps = bad['steps'][:-1] + [last | update]
            (path / 'report.json').write_text(json.dumps(bad | dict(steps=steps)), 'utf-8')
            with self.subTest(update=update), self.assertRaises(SystemExit):
                preview_session.main(self.args + ['--retry-rollback', path.name])
        for options in (['--allow-capture', '--check-rollback'], ['--check-rollback', '9'],
                        ['--allow-capture', '--retry-rollback', path.name], ['--retry-rollback', bar.name],
                        ['--allow-capture', '--retry-bar', path.name]):
            with self.assertRaises(SystemExit):
                preview_session.main(self.args + options)
        for changed in [dict(output='renderer-readback'), dict(failure='pixel-mismatch'),
                        dict(recipe=bad['recipe'] | dict(expected_step=50.0)),
                        dict(group=bad['group'] | dict(a_image=dict(size=[1, 1], encoding='srgb'))),
                        dict(steps=bad['steps'][:-1]), dict(steps=bad['steps'] + bad['steps']),
                        dict(steps=bad['steps'][:7] + [bad['steps'][7] | dict(revision=8)] + bad['steps'][8:])]:
            (path / 'report.json').write_text(json.dumps(bad | changed), 'utf-8')
            with self.assertRaises(SystemExit):
                preview_session.main(self.args + ['--retry-rollback', path.name])
        self.build.assert_not_called()
        self.transport.assert_not_called()


if __name__ == '__main__':
    unittest.main()
