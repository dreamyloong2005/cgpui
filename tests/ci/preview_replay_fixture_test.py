"""Exercise the real session driver and decoder against in-memory CG1 tickets."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from preview_client_fixture_test import FRAME, WINDOWS
import preview_session
import preview_replay


def script(base=12, delta=0, broken=False):
    a, b = f'{base} 3', f'{base+3} 7'
    receipts = []

    def add(target, body, pixels=b''):
        receipts.append((f'CG1 {len(receipts)+1} {target} {body} {len(pixels)}', pixels))

    def handshake(finished=False):
        left, right = a.replace(' ', ','), b.replace(' ', ',')
        x, y = (8, 9) if finished else (4, 6)
        add('0 0', WINDOWS.replace('capture=0', 'capture=1').replace(
            '12,3,4 b=15,7,6', f'{left},{x+delta} b={right},{y+delta}'))

    def frame(target, number, percent, focused=True, capture=False, reload=False):
        fields = FRAME.replace('frame=5', f'frame={number+delta}').replace('percent=25', f'percent={percent}')
        fields = fields.replace('dpi=1.25', 'dpi=1').replace('focused=0', f'focused={int(focused)}')
        if reload:
            fields = fields.replace('revision=0', 'revision=8').replace('100,148,200', '136,158,128')
        if len(receipts) in (3, 4):
            fields += ' dispatch=' + str(17 + len(receipts))
        if not capture:
            return add(target, fields)
        color = '40C080' if reload else '00FF00'
        if broken and reload:
            color = 'FF0000'
        row = bytes.fromhex(color + 'FF') * percent + bytes.fromhex('0000FFFF') * (100-percent)
        image = (b'\0' * 600 + row + b'\0' * 600) * 240
        add(target, fields + ' width=400 height=240 encoding=linear', image)

    handshake()
    frame(a, 4, 25, False)
    frame(b, 6, 75, False)
    frame(b, 7, 25)
    frame(a, 5, 75)
    frame(a, 5, 75)
    frame(a, 6, 75, capture=True)
    add(a, f'ok revision=8 frame={7+delta} other={8+delta}')
    frame(a, 8, 75, capture=True, reload=True)
    frame(b, 9, 25, capture=True, reload=True)
    handshake(True)
    return receipts


class PreviewFixture(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.object(preview_session, 'ROOT', self.root))
        self.enterContext(patch.object(sys, 'platform', 'linux'))
        self.out = self.enterContext(redirect_stdout(StringIO()))
        self.enterContext(redirect_stderr(StringIO()))
        self.build = self.enterContext(patch.object(preview_session, 'stage'))
        self.build.return_value = ('preview', dict(sha256='0'*64))
        self.transport = self.enterContext(patch.object(preview_replay, 'Child'))
        self.child = self.transport.return_value.__enter__.return_value
        self.args = ['--system', 'x11', '--backend', 'vulkan']

    def run_case(self, replies, code=1, *options):
        before = set(self.root.rglob('report.json'))
        self.child.exchange.side_effect = replies
        self.assertEqual(preview_session.main(self.args + ['--allow-capture', *(options or ['--check-bar'])]), code)
        path, = set(self.root.rglob('report.json')) - before
        return path.parent, json.loads(path.read_text())


class ReplayTests(PreviewFixture):
    def test_failed_crop_retry_resolves_fresh_targets_and_preserves_first_failure(self):
        old, report = self.run_case(script(broken=True))
        self.assertEqual((report['outcome'], report['failure']), ('failed', 'pixel-mismatch'))
        self.assertEqual(report['steps'][-1]['comparison']['mismatched'], 73*18)
        self.assertEqual(report['steps'][-1]['tree']['revision'], 8)
        self.assertEqual(report['steps'][3]['event']['sequence'], 20)
        self.assertEqual(report['steps'][7]['frames'], {'a': 7, 'b': 8})
        self.assertEqual(self.child.exchange.call_count, 9)
        self.assertEqual(sorted(p.stem for p in old.glob('*.png')), ['actual', 'diff', 'expected'])
        saved = {p: p.read_bytes() for p in old.iterdir()}
        self.build.return_value = ('preview', dict(sha256='1'*64))
        self.child.exchange.reset_mock()
        new, retried = self.run_case(script(24, 50), 0, '--retry-bar', old.name)
        self.assertEqual(retried['outcome'], 'passed')
        self.assertEqual(retried['retry_of']['outcome'], 'failed')
        self.assertFalse(retried['retry_of']['same_build'])
        self.assertEqual(retried['retry_of']['run_id'], old.name)
        self.assertEqual(retried['steps'][7]['frames'], {'a': 57, 'b': 58})
        self.assertEqual(self.child.exchange.call_args_list[5].args[0], 'CG1 6 3000 24 3 wait 55 75')
        self.assertEqual(saved, {p: p.read_bytes() for p in old.iterdir()})
        self.assertFalse(list(new.glob('*.png')))
        self.assertNotIn('actual.png', (new / 'index.html').read_text(encoding='utf-8'))
        self.assertEqual(self.child.finish.call_count, 2)
        self.assertEqual(self.transport.call_count, 2)

    def test_no_unconfirmed_dispatch_or_reversed_frame_sequence(self):
        for index, source, replacement, status in [
                (3, ' dispatch=20', '', 'invalid-receipt'), (4, 'dispatch=21', 'dispatch=20', 'unconfirmed-dispatch'),
                (4, 'dispatch=21', 'dispatch=-1', 'invalid-receipt'), (1, 'root=0', 'root=0 dispatch=7', 'invalid-receipt'),
                (10, '15,7,9', '15,7,8', 'stale-frame'), (10, '12,3,8', '12,3,7', 'stale-frame')]:
            replies = script()
            head, data = replies[index]
            replies[index] = head.replace(source, replacement), data
            root, failure = self.run_case(replies)
            self.assertEqual(failure['failure'], status)
            self.assertFalse(list(root.glob('*.png')))

    def test_no_substitution_for_missing_stale_or_malformed_tickets(self):
        for status, edit in [('readback', ''), ('stale-frame', 'frame=7'), ('wrong-revision', 'revision=7'),
                             ('invalid-receipt', 'extra=private'), ('slider-state', 'percent=25')]:
            replies = script()
            header, data = replies[8]
            if edit:
                field = next((s for s in header.split() if s.startswith(edit.split('=')[0]+'=')), None)
                head = header.replace(field, edit) if field else header.replace('ok ', 'ok '+edit+' ')
                replies[8] = head, data
            else:
                replies[8] = 'CG1 9 12 3 readback 0', b''
            root, report = self.run_case(replies)
            self.assertEqual(report['failure'], status)
            self.assertFalse(list(root.glob('*.png')))
            self.assertNotIn('private', str(report) + (root / 'index.html').read_text(encoding='utf-8'))

    def test_timeouts_and_bad_exit_cannot_report_success(self):
        replies = script()
        replies[3] = TimeoutError('private')
        _, failure = self.run_case(replies)
        self.assertEqual(failure['steps'][-1]['status'], 'unconfirmed')
        self.assertEqual(failure['failure'], 'deadline')
        self.child.finish.assert_not_called()
        self.child.finish.side_effect = RuntimeError('private')
        _, exit_failure = self.run_case(script())
        self.assertEqual(exit_failure['failure'], 'session-error')
        _, both = self.run_case(script(broken=True))
        self.assertEqual((both['failure'], both['interruption']), ('pixel-mismatch', 'session-error'))
        self.assertNotIn('private', str([failure, exit_failure, both]) + self.out.getvalue())


if __name__ == '__main__':
    unittest.main()
