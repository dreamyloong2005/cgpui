"""P0 Progress trace correlation with scripted clocks, no preview or GPU."""
from contextlib import nullcontext, redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import measure_preview_reload as cli
import preview_reload_probe as probe
from preview_reload_trace import Request, join, summarize

EMPTY = '0 0 0 0 0 0 0 0 0'
A = '2 25 21 1 2 3 4 5 6'
B = '1 50 10 1 1 1 1 1 5'
LINE = f'2 2 30 60 {A} {B}'
RELOAD = Request(2, 'reload', 'a', 70)


class ReloadTrace(unittest.TestCase):
    def test_relative_durations_and_frame_order(self):
        log = f'{LINE}\r\n3 1 5 5 {EMPTY} {EMPTY}\r\n4 2 1 55 {EMPTY} {B}\r\n'
        reload, tree, act = join(log, [RELOAD, Request(3, 'tree', 'a', 5), Request(4, 'act', 'b', 60)])
        self.assertEqual((reload['polls'], reload['first_poll_ns'], reload['host_ns']), (2, 30, 60))
        # The first callback happened inside poll. Do not subtract it twice.
        self.assertEqual(reload['outside_host_ns'], 10)
        self.assertEqual(reload['frames']['a'], dict(count=2, first_callback_ns=25, total_ns=21,
            stages_ns=dict(pacing_wait=1, resource_preparation=2, image_acquisition=3,
                           command_recording=4, queue_submission=5, presentation=6)))
        self.assertEqual(tree['frames'], {'a': None, 'b': None})
        self.assertEqual(act['frames']['b'], reload['frames']['b'])
        self.assertIsNone(act['frames']['a'])

    def test_reject_broken_or_uncorrelated_traces(self):
        for bad in ('', LINE[:-2], LINE + ' 0', LINE + '\n' + LINE, LINE.replace(' ', '\t', 1)):
            self.assertRaises(ValueError, join, bad, [RELOAD])
        self.assertRaises(ValueError, join, '', [])
        for index, value in ((0, 1), (1, 0), (1, -1), (1, 10**20), (2, 0), (2, 61), (3, 71),
                             (4, 0), (5, 20), (6, 0), (10, 8), (13, 0), (14, 61), (21, 3)):
            words = LINE.split()
            words[index] = str(value)
            with self.subTest(index=index, value=value), self.assertRaises(ValueError):
                join(' '.join(words), [RELOAD])
        for request in (Request(3, 'reload', 'a', 70), Request(2, 'tree', 'c', 70),
                        Request(2, 'reload', 'b', 70), Request(2, 'pick', 'b', 70)):
            self.assertRaises(ValueError, join, LINE, [request])
        for missing, window in ((A, 'a'), (B, 'b')):
            line = LINE.replace(missing, EMPTY)
            self.assertRaises(ValueError, join, line, [RELOAD])
            self.assertRaises(ValueError, join, line, [Request(2, 'act', window, 70)])
        requests = [Request(i, 'tree', 'a', 5) for i in range(2, 4099)]
        lines = [f'{r.number} 1 5 5 {EMPTY} {EMPTY}' for r in requests]
        self.assertEqual(len(join('\n'.join(lines[:-1]), requests[:-1])), 4096)
        self.assertRaises(ValueError, join, '\n'.join(lines), requests)

    def test_tail_thresholds_are_per_request_not_summed(self):
        stage = '1 400000050 400000000 0 0 0 0 0 400000000'
        log = f'{LINE}\n3 2 30 60 {A} {B}\n4 2 30 400000060 {A} {stage}\n5 2 30 60 {A} {B}'
        spans = [399_999_999, 400_000_000, 400_000_100, 400_000_060]
        report = summarize(join(log, [Request(i, 'reload', 'a', ns) for i, ns in enumerate(spans, 2)]))
        self.assertEqual(report['slow_ids'], [3, 4, 5])
        self.assertEqual(report['slow_outside_host'], 1)
        self.assertEqual(report['slow_stages']['presentation'], 1)
        self.assertEqual(sum(report['slow_stages'].values()), 1)
        self.assertEqual(report['extra_frame_requests'], 4)
        self.assertEqual(report['client'], dict(p50_ns=400_000_000, p95_ns=400_000_100))
        self.assertEqual(report['host'], dict(p50_ns=60, p95_ns=400_000_060))


class ReloadProbe(unittest.TestCase):
    def test_entry_requires_unique_markers(self):
        source = (probe.ROOT / 'examples/inspector/preview.cpp').read_text('utf-8')
        text = probe.entry(source)
        self.assertIn('reload_trace::frame(frame, frame.window_runtime_id == b)', text)
        self.assertLess(text.index('host->start(*first)'), text.index('reload_trace::begin()'))
        self.assertIn('reload_trace::begin(); host->start(*request)', text)
        self.assertIn('host->poll(); reload_trace::polled(bool(reply))', text)
        self.assertLess(text.index('app->run('), text.index('reload_trace::save()'))
        for marker in ('int main(', 'host->start(*first);', 'auto reply = host->poll();'):
            self.assertRaises(ValueError, probe.entry, source.replace(marker, ''))
            self.assertRaises(ValueError, probe.entry, source + marker)

    def test_timed_client_excludes_handshake_and_failed_replies(self):
        replies = [SimpleNamespace(number=i, status=status) for i, status in enumerate(('ok', 'ok', 'stale'), 1)]
        with (patch.object(probe.Client, 'call', side_effect=replies),
              patch.object(probe.time, 'perf_counter_ns', side_effect=[0, 7, 9, 51, 55, 63])):
            client = probe.TimedClient(None, 'x11', 'vulkan')
            self.assertFalse(client.requests)
            client.call('act', 'b', 'demo/slider left')
            self.assertRaises(RuntimeError, client.call, 'tree')
            self.assertEqual(client.requests, [Request(2, 'act', 'b', 42)])

    def test_alternating_reload_and_lost_revision(self):
        client = Mock()
        with (patch.object(probe, '_act') as act, patch.object(probe, 'verify_step') as verify,
              patch.object(probe, 'frames', return_value=((2, 3), 8)),
              patch.object(probe, 'apply', return_value=8) as apply, patch.object(probe.time, 'sleep') as sleep):
            probe.exercise(client, 2, 300)
            self.assertEqual([c.args[1:] for c in act.call_args_list], [('a', 'right', 75), ('b', 'left', 25)])
            self.assertEqual(apply.call_args_list, [call(client, n, (2, 3)) for n in (5, 50)])
            self.assertEqual([c.args[1] for c in verify.call_args_list], [5, 50])
            self.assertEqual(sleep.call_args_list, [call(.0003)] * 2)
            apply.return_value = 9
            self.assertRaises(RuntimeError, probe.exercise, client, 2, 0)
            self.assertEqual(sleep.call_count, 2)

    def test_isolated_entry_and_software_opt_in(self):
        work = Path(self.enterContext(TemporaryDirectory()))
        app = work / 'examples/inspector'
        app.mkdir(parents=True)
        original = (probe.ROOT / 'examples/inspector/preview.cpp').read_text('utf-8')
        client = SimpleNamespace(device=('475055', '1'), requests=[
            RELOAD, Request(3, 'act', 'a', 70), Request(4, 'tree', 'b', 5)])
        with (patch.object(probe, 'build_preview', return_value=(work, work / 'preview', {})),
              patch.object(probe, 'source_workspace', return_value=nullcontext((work, 2))),
              patch.object(probe, 'Child') as start, patch.object(probe, 'TimedClient', return_value=client),
              patch.object(probe, 'exercise') as exercise, patch.object(sys, 'platform', 'linux'),
              patch.dict(probe.os.environ, CGPUI_TOKEN='not-inherited')):
            def finish():
                root = start.call_args.kwargs['cwd']
                (root / 'reload.trace').write_text(f'{LINE}\n3 2 30 60 {A} {EMPTY}\n4 1 5 5 {EMPTY} {EMPTY}', 'ascii')

            start.return_value.__enter__.return_value.finish.side_effect = finish
            for software in (False, True):
                (app / 'preview.cpp').write_text(original, 'utf-8')
                if not software:
                    self.assertRaises(RuntimeError, probe.probe, 'x11', 'vulkan', 2, 1, 0, False)
                    exercise.assert_not_called()
                    continue
                result = probe.probe('x11', 'vulkan', 2, 1, 0, True)
            self.assertEqual(start.call_args.args[0], [work / 'preview', '--rebuild'])
            self.assertNotIn('CGPUI_TOKEN', start.call_args.kwargs['env'])
            self.assertTrue(result['software'])
            self.assertEqual((result['level'], result['input'], result['physical']), ('T2', 'injected', 'unverified'))
            self.assertEqual(result['summary']['reload']['count'], 1)

    def test_cli_bounds_and_opt_in_tail_exit(self):
        args = ['--system', 'wayland', '--backend', 'vulkan']
        report = {'summary': {'reload': {'slow_ids': []}, 'tree': {'slow_ids': [4]}}}
        with (patch.object(sys, 'platform', 'linux'), patch.object(cli, 'probe', return_value=report) as run,
              redirect_stderr(StringIO()), redirect_stdout(StringIO()) as output):
            for bad in (['--count', '1'], ['--count', '201'], ['--jobs', '0'], ['--jobs', '17'],
                        ['--gap-us', '-1'], ['--gap-us', '100001'], ['--backend', 'dx12'], ['--fail']):
                with self.subTest(args=bad), self.assertRaises(SystemExit) as error:
                    cli.main(args + bad)
                self.assertEqual(error.exception.code, 2)
            run.assert_not_called()
            self.assertEqual(cli.main(args), 0)
            self.assertEqual(json.loads(output.getvalue()), report)
            self.assertEqual(cli.main(args + ['--allow-software', '--fail-on-tail', '--gap-us', '0']), 1)
            run.assert_called_with('wayland', 'vulkan', 4, 48, 0, True, native_submit=False, thread_cpu=False,
                                   layout=None, upper=False)
            self.assertEqual(cli.main(args + ['--native-submit']), 0)
            run.assert_called_with('wayland', 'vulkan', 4, 48, 300, False, native_submit=True, thread_cpu=False,
                                   layout=None, upper=False)
            report['summary']['tree']['slow_ids'] = []
            self.assertEqual(cli.main(args + ['--fail-on-tail']), 0)
            run.side_effect = ValueError('incomplete')
            with self.assertRaises(SystemExit) as error:
                cli.main(args)
            self.assertEqual(error.exception.code, 1)


if __name__ == '__main__':
    unittest.main()
