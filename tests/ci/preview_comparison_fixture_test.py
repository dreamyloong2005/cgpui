"""Check the offline P0 comparison, including invalid or unmatched trials."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import compare_preview_reload as comparison
from preview_reload_trace import Request, join, summarize


def report(layout, count=2, elapsed=90):
    single = layout == 'single'
    frame = '1 20 12 1 1 1 1 7 1'
    empty = '0 0 0 0 0 0 0 0 0'
    requests, lines = [], []
    for n, (verb, target) in enumerate(comparison.workload(count, single), 2):
        requests.append(Request(n, verb, target, elapsed))
        a = verb == 'reload' or (verb, target) == ('act', 'a')
        b = not single and (verb == 'reload' or (verb, target) == ('act', 'b'))
        lines.append(f'{n} 1 32 32 {frame if a else empty} {frame if b else empty} '
                     + ('5 6 0' if a else '0 0 0') + ' ' + ('5 6 15625000' if b else '0 0 0'))
    rows = join('\n'.join(lines), requests, native_submit=True, thread_cpu=True, single=single)
    for row in rows:
        row['layout_checks_ns'] = [3, 5]
    groups = {v: dict(summarize([r for r in rows if r['verb'] == v]), slow_native_submit=0)
              for v in ('reload', 'tree', 'act')}
    return dict(system='win32', adapter='GPU', software=False, backend='dx12', mcpp='test', triple='test',
                layout=layout, level='T2', input='injected', physical='unverified', gap_us=300,
                windows=1 if single else 2, thread_cpu=True, native_submit=True, summary=groups, requests=rows,
                desktop=[dict(session='unlocked', remote=False, ac_line=1) for _ in range(2)],
                layout_checks=dict(samples=len(rows)*2, total_ns=len(rows)*8, peak_ns=5))


class Comparison(unittest.TestCase):
    def setUp(self):
        self.pair = [report('separated'), report('covered')]

    def test_require_matched_trials(self):
        single = report('single')
        layouts = comparison.compare([*self.pair, single])['layouts']
        self.assertEqual(layouts['single']['frames'], 12)
        self.assertEqual(layouts['covered']['frames'], 14)
        self.assertEqual(layouts['separated']['cpu_over_bracket'], 7)
        self.assertNotIn('occlusion_window', layouts['covered'])
        self.assertNotIn('occluder_checks', layouts['covered'])
        upper = [dict(r, edge='upper') for r in [*self.pair, single]]
        self.assertEqual(comparison.compare(upper)['edge'], 'upper')
        upper[0]['edge'] = 'lower'
        self.assertRaises(ValueError, comparison.compare, upper)
        self.assertRaises(ValueError, comparison.compare, self.pair)
        for wrong in (report('covered'), report('single', count=3), dict(single, adapter='other'),
                      dict(single, edge='upper'), dict(single, edge='unknown'),
                      dict(single, backend='vulkan'), dict(single, gap_us=0), dict(single, software=True),
                      dict(single, physical='verified'), dict(single, windows=2), dict(single, thread_cpu=False)):
            self.assertRaises(ValueError, comparison.compare, [wrong, *self.pair])
        single['desktop'][1]['session'] = 'locked'
        self.assertRaises(RuntimeError, comparison.compare, [single, *self.pair])

    def test_no_new_evidence_in_legacy_trials(self):
        for value in (0, 2, False):
            single = report('single')
            single['requests'][-1]['occluder_checks'] = value
            self.assertRaises(ValueError, comparison.compare, [single, *self.pair])
        legacy = [dict(r, edge='lower') for r in [report('single'), *self.pair]]
        self.assertRaises(ValueError, comparison.compare, [*legacy, dict(report('occluded'), edge='lower')])
        legacy[0]['occlusion_window'] = False
        self.assertRaises(ValueError, comparison.compare, legacy)

    def test_reject_mutated_samples_and_summary(self):
        for path, value in [(('id',), 1), (('verb',), 'tree'), (('window',), 'b'), (('polls',), False),
                            (('layout_checks_ns', 0), 54), (('host_ns',), 35), (('frames', 'a'), None),
                            (('frames', 'a', 'submit_bracket_ns'), 4), (('frames', 'a', 'submit_cpu_ns'), 1),
                            (('frames', 'a', 'count'), 2), (('frames', 'a', 'stages_ns', 'presentation'), 3)]:
            single = report('single')
            item = single['requests'][0]
            for key in path[:-1]:
                item = item[key]
            item[path[-1]] = value
            self.assertRaises(ValueError, comparison.compare, [single, *self.pair])
        single = report('single')
        single['summary']['tree']['client']['p95_ns'] += 1
        self.assertRaises(ValueError, comparison.compare, [single, *self.pair])

    def test_emit_all_slow_ids_before_exit(self):
        directory = Path(self.enterContext(TemporaryDirectory()))
        args = []
        for trial in [*self.pair, report('single', elapsed=400_000_000)]:
            path = directory / trial['layout']
            path.write_text(json.dumps(trial), 'utf-8')
            args.append(str(path))
        with redirect_stdout(StringIO()) as output:
            self.assertEqual(comparison.main(args), 1)
        self.assertEqual(json.loads(output.getvalue())['layouts']['single']['slow_ids'], list(range(2, 30)))
        path.write_bytes(b'')
        with redirect_stderr(StringIO()), self.assertRaises(SystemExit) as error:
            comparison.main(args)
        self.assertEqual(error.exception.code, 2)


if __name__ == '__main__':
    unittest.main()
