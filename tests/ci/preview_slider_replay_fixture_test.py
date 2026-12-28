"""Run the CG1 control-retirement recipe without starting a process or opening a display."""
import json
import unittest

from preview_replay_fixture_test import FRAME, WINDOWS, PreviewFixture, script
from preview_slider_fixture_test import capture
import preview_session


def slider_script(base=12, delta=0, broken=False):
    replies = script(base, delta)[:5]  # Same two windows, trees and traced actions.
    a, b = f'{base} 3', f'{base+3} 7'

    def add(target, fields, data=b''):
        replies.append((f'CG1 {len(replies)+1} {target} {fields} {len(data)}', data))

    def tree(frame, revision, rect):
        fields = FRAME.replace('dpi=1.25', 'dpi=1').replace('frame=5', f'frame={frame+delta}')
        return fields.replace('revision=0', f'revision={revision}').replace('100,148,200,24', rect)

    add(a, f'ok revision=6 frame={6+delta} other={8+delta}')
    add(b, tree(8, 6, '272,148,64,24') + ' demo/value=64,148,200,24 demo/controls=64,148,272,24'
           ' editing=0 children=demo/value:slider,demo/slider:number')
    add(a, f'ok revision=8 frame={7+delta} other={9+delta}')
    pixels = capture().pixels
    add(b, tree(10, 8, '136,148,128,24') + ' demo/controls=136,148,128,24 editing=0'
           ' children=demo/slider:slider width=400 height=240 encoding=linear',
        bytes(len(pixels)) if broken else pixels)
    add('0 0', WINDOWS.replace('capture=0', 'capture=1').replace(
        '12,3,4 b=15,7,6', f'{base},3,{7+delta} b={base+3},7,{10+delta}'))
    return replies


class SliderReplayTests(PreviewFixture):
    def test_retire_editor_before_capture_and_retry_on_new_targets(self):
        old, failed = self.run_case(slider_script(broken=True), 1, '--check-slider')
        self.assertEqual(failed['recipe']['scene'], 'progress-retire-slider-v1')
        self.assertEqual(failed['recipe']['expected_fill'], '66D9C4')
        self.assertEqual(failed['failure'], 'pixel-mismatch')
        self.assertGreater(failed['steps'][-1]['comparison']['mismatched'], 0)
        self.assertEqual(self.child.exchange.call_count, 9)
        self.assertEqual(sorted(p.stem for p in old.glob('*.png')), ['actual', 'diff', 'expected'])
        saved = {p: p.read_bytes() for p in old.iterdir()}
        self.child.exchange.reset_mock()
        new, passed = self.run_case(slider_script(24, 50), 0, '--retry-slider', old.name)
        self.assertEqual(passed['outcome'], 'passed')
        self.assertEqual(passed['retry_of']['run_id'], old.name)
        self.assertEqual(passed['recipe'], failed['recipe'])
        self.assertEqual(saved, {p: p.read_bytes() for p in old.iterdir()})
        self.assertFalse(list(new.glob('*.png')))
        steps = passed['steps']
        self.assertEqual(steps[3]['event']['sequence'], 20)
        self.assertEqual(steps[5]['frames'], {'a': 56, 'b': 58})
        self.assertFalse(steps[6]['tree']['focused'])
        self.assertFalse(steps[6]['tree']['editing'])
        self.assertEqual(steps[6]['tree']['slider'], [64, 148, 200, 24])
        self.assertEqual(steps[6]['tree']['number_bounds'], [272, 148, 64, 24])
        self.assertEqual(steps[7]['frames'], {'a': 57, 'b': 59})
        self.assertEqual(steps[8]['tree']['revision'], 8)
        self.assertEqual(steps[8]['tree']['children'], 'demo/slider:slider')
        self.assertEqual(steps[8]['tree']['slider'], [136, 148, 128, 24])
        self.assertEqual(steps[9]['frames'], {'a': 57, 'b': 60})
        lines = [call.args[0] for call in self.child.exchange.call_args_list]
        self.assertEqual([line.split()[5] for line in lines],
                         'windows tree tree act act reload tree reload capture windows'.split())
        self.assertEqual(lines[3:5], ['CG1 4 3000 27 7 act demo/slider left trace',
                                     'CG1 5 3000 24 3 act demo/slider right trace'])
        self.assertEqual(lines[6], 'CG1 7 3000 27 7 tree')
        self.assertEqual(lines[8], 'CG1 9 3000 27 7 capture')
        swap, single = [json.loads(lines[i].split(' reload ')[1]) for i in (5, 7)]
        self.assertEqual(swap['controls']['children'],
                         [dict(key='demo/value', type='slider'), dict(key='demo/slider', type='number')])
        self.assertEqual(single['controls']['children'], [dict(key='demo/slider', type='slider')])
        self.assertEqual(single['layout']['demo/slider']['width'], 128)
        self.assertEqual(self.transport.call_count, 2)

    def test_abort_at_first_failed_assertion(self):
        for step, source, replacement, reason in [
                (4, ' dispatch=20', '', 'invalid-receipt'),
                (5, 'dispatch=21', 'dispatch=20', 'unconfirmed-dispatch'),
                (6, 'revision=6', 'revision=5', 'reload-not-confirmed'),
                (6, 'other=8', 'other=7', 'reload-not-confirmed'),
                (7, 'demo/value:slider,demo/slider:number', 'demo/slider:number,demo/value:slider', 'unexpected-tree'),
                (7, 'focused=0', 'focused=1', 'slider-state'),
                (7, 'editing=0', 'editing=1', 'slider-state'),
                (7, 'percent=25', 'percent=75', 'slider-state'),
                (7, 'demo/slider=272', 'demo/slider=270', 'layout'),
                (7, 'demo/value=64', 'demo/value=63', 'layout'),
                (7, 'demo/controls=64', 'demo/controls=62', 'layout'),
                (8, 'frame=7', 'frame=6', 'reload-not-confirmed'),
                (9, 'demo/slider:slider', 'demo/slider:number', 'invalid-receipt'),
                (9, 'demo/controls=136', 'demo/controls=100', 'layout'),
                (9, 'focused=0', 'focused=1', 'slider-state'),
                (9, 'frame=10', 'frame=9', 'stale-frame'),
                (9, 'revision=8', 'revision=6', 'wrong-revision'),
                (10, '15,7,10', '15,7,9', 'stale-frame')]:
            with self.subTest(step=step, field=source):
                replies = slider_script()
                header, data = replies[step-1]
                self.assertIn(source, header)
                replies[step-1] = header.replace(source, replacement), data
                self.child.exchange.reset_mock()
                run, failed = self.run_case(replies, 1, '--check-slider')
                self.assertEqual(failed['failure'], reason)
                self.assertEqual(self.child.exchange.call_count, step)
                self.assertFalse(list(run.glob('*.png')))

    def test_only_compatible_slider_failures_with_explicit_capture_can_retry(self):
        slider, failed = self.run_case(slider_script(), 1, '--check-slider', 'ff0000')
        self.assertEqual(failed['recipe']['expected_fill'], 'FF0000')
        self.assertEqual(failed['failure'], 'pixel-mismatch')
        bar, _ = self.run_case(script(broken=True))
        self.build.reset_mock()
        self.transport.reset_mock()
        for options in (['--check-slider'], ['--retry-slider', slider.name],
                        ['--allow-capture', '--check-slider', 'xyz123'],
                        ['--allow-capture', '--retry-bar', slider.name],
                        ['--allow-capture', '--retry-slider', bar.name]):
            with self.subTest(options=options), self.assertRaises(SystemExit):
                preview_session.main(self.args + options)
        self.build.assert_not_called()
        self.transport.assert_not_called()

    def test_retry_rejects_inconsistent_replacement_or_capture_evidence_before_build(self):
        old, failed = self.run_case(slider_script(broken=True), 1, '--check-slider')
        self.build.reset_mock()
        self.transport.reset_mock()
        for index, update in [(6, dict(children='demo/slider:slider')), (6, dict(revision=5)),
                              (6, dict(frame=9)), (6, dict(focused=True)), (6, dict(editing=True)),
                              (6, dict(number_bounds=[10, 10, 2, 2])), (8, dict(controls=[0, 0, 1, 1])),
                              (8, dict(editing=True)), (8, dict(focused=True)), (8, dict(percent=75)),
                              (8, dict(frame=9)), (8, dict(children='demo/value:number'))]:
            modified = json.loads(json.dumps(failed))
            modified['steps'][index]['tree'].update(update)
            (old / 'report.json').write_text(json.dumps(modified), encoding='utf-8')
            with self.subTest(index=index, update=update), self.assertRaises(SystemExit):
                preview_session.main(self.args + ['--allow-capture', '--retry-slider', old.name])
        self.build.assert_not_called()
        self.transport.assert_not_called()


if __name__ == '__main__':
    unittest.main()
