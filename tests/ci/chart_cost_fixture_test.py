"""Offline checks for the lab_charts_cost protocol and paired CPU measurements."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from scripts.dev.chart_cost_samples import parse, compare
from scripts.dev.compare_chart_cost import collect


HEADER = ('charts.cost initial=1000000 dpi=1 sampling=extrema input=injected '
          'update=handler_or_show_or_append redraw=layout_plus_paint_list '
          'upload=request_only gpu=0 physical_input=0')
GROUPS = {
    'idle': (3474, 28635, 0), 'hover': (3474, 28635, 0), 'pan': (2877, 23476, 30),
    'append_history': (2882, 23476, 0), 'append_follow': (2849, 23475, 30),
    'append_full': (3490, 29678, 30),
}
STAGES = ('update', 'layout', 'paint', 'redraw')


def report(redraw=10, update=1):
    lines = [HEADER]
    for name, (vertices, inspected, builds) in GROUPS.items():
        append = name.startswith('append_')
        before, after = (1020480, 1143360) if append else (1000000, 1000000)
        full = name in ('idle', 'hover', 'append_full')
        lines.append(
            f'charts.cost group={name} clock=cpu_wall renderer=none present=0 plot=1024x422 '
            f'warmup=5 rounds=30 append_per_step={4096 if append else 0} '
            f'source_before={before} source_after={after} visible_before={before if full else 250000} '
            f'visible_after={after if full else 250000} vertices_after={vertices} inspected_cached={inspected} '
            f'queries_delta={builds} builds_delta={builds} upload_requests_delta={builds} '
            f'requested_bytes_delta={51855360 if builds else 0} '
            f'update_p50_us={update:.3f} update_p95_us=2.000 '
            f'layout_p50_us={redraw - 1:.3f} layout_p95_us={redraw:.3f} '
            f'paint_p50_us=1.000 paint_p95_us=2.000 redraw_p50_us={redraw:.3f} '
            f'redraw_p95_us={redraw + 2:.3f} checks=ok')
    return '\n'.join(lines) + '\n'


class ChartCostTests(unittest.TestCase):
    def test_rows_keep_wire_values(self):
        rows = parse(report().replace('\n', '\r\n'))
        self.assertEqual(list(rows), list(GROUPS))
        self.assertEqual(rows['append_history']['group'], 'append_history')
        self.assertEqual(rows['append_full']['requested_bytes_delta'], '51855360')
        self.assertEqual(rows['hover']['paint_p95_us'], '2.000')

    def test_header_order_and_unique_groups(self):
        lines = report().splitlines()
        for invalid in ([], lines[1:], lines[:-1], ['noise'] + lines, lines + lines[-1:],
                        [HEADER, lines[2], lines[1], *lines[3:]], [HEADER, lines[2], *lines[2:]]):
            with self.subTest(lines=len(invalid)), self.assertRaises(ValueError):
                parse('\n'.join(invalid) + '\n')

    def test_protocol_and_workload(self):
        text = report()
        for old, bad in (
            ('gpu=0', 'gpu=1'), ('renderer=none', 'renderer=vulkan'), ('present=0', 'present=1'),
            ('plot=1024x422', 'plot=1024x421'), ('warmup=5', 'warmup=0'), ('rounds=30', 'rounds=29'),
            ('checks=ok', 'checks=fail'), ('checks=ok', 'checks=ok extra=1'), (' clock=cpu_wall', ''),
            ('checks=ok', 'checks=ok checks=ok'), ('append_per_step=4096', 'append_per_step=0'),
            ('source_before=1020480', 'source_before=1000000'), ('source_after=1143360', 'source_after=1'),
            ('visible_before=250000', 'visible_before=1'), ('visible_after=1143360', 'visible_after=250000'),
            ('vertices_after=3474', 'vertices_after=0'), ('inspected_cached=28635', 'inspected_cached=-1'),
            ('queries_delta=0', 'queries_delta=1'), ('builds_delta=30', 'builds_delta=29'),
            ('upload_requests_delta=30', 'upload_requests_delta=0'), ('requested_bytes_delta=0', 'requested_bytes_delta=1'),
            ('requested_bytes_delta=51855360', 'requested_bytes_delta=51855359'),
        ):
            with self.subTest(old=old, bad=bad):
                self.assertIn(old, text)
                with self.assertRaises(ValueError):
                    parse(text.replace(old, bad, 1))

    def test_all_timings_required_finite_and_ordered(self):
        text = report()
        for stage in STAGES:
            for quantile in ('p50', 'p95'):
                key = f'{stage}_{quantile}_us'
                field = next(token for token in text.split() if token.startswith(key + '='))
                for bad in ('', field + ' ' + field, key + '=nan', key + '=inf', key + '=-0.001'):
                    with self.subTest(key=key, bad=bad), self.assertRaises(ValueError):
                        parse(text.replace(field, bad, 1))
            with self.subTest(stage=stage), self.assertRaises(ValueError):
                parse(text.replace(f'{stage}_p50_us=', f'{stage}_p50_us=9', 1))

    def test_paired_changes_not_ratio_of_medians(self):
        values = [(10, 5), (20, 10), (100, 125), (80, 80)]
        pairs = [[parse(report(a, int(i != 0))), parse(report(b))] for i, (a, b) in enumerate(values)]
        result = compare(pairs)
        self.assertEqual(set(result), set(GROUPS))
        for group in result.values():
            self.assertEqual(set(group), {f'{s}_{q}_us' for s in STAGES for q in ('p50', 'p95')})
            metric = group['redraw_p50_us']
            self.assertEqual(metric['medians'], [50.0, 45.0])
            self.assertAlmostEqual(metric['median_change'], -25.0)  # ratio of medians would give -10%
            self.assertEqual(metric['wins'], 2)
            self.assertIsNone(group['update_p50_us']['median_change'])
            self.assertEqual(group['update_p95_us']['median_change'], 0.0)

    def test_rejects_unbalanced_pairs_or_workload_drift(self):
        a, b = parse(report()), parse(report(12))
        changed = parse(report())
        changed['append_full']['inspected_cached'] = '29679'
        for pairs in ([], [[a, b]], [[a, b]] * 3, [[a, b], [a, changed]], [[a, b], [changed, changed]]):
            with self.subTest(count=len(pairs)), self.assertRaises(ValueError):
                compare(pairs)


    @patch('scripts.dev.compare_chart_cost.subprocess.check_output')
    def test_warmup_order_and_input_identity(self, run):
        with TemporaryDirectory() as folder:
            a, b = [Path(folder) / name for name in ('before', 'after')]
            a.write_bytes(b'a')
            b.write_bytes(b'a')
            with self.assertRaises(ValueError):
                collect(a, b, 2)
            run.assert_not_called()
            b.write_bytes(b'b')
            run.side_effect = [report(n) for n in (50, 60, 10, 20, 30, 40)]
            result = collect(a, b, 2)
            order = [Path(call.args[0][0]).name for call in run.call_args_list]
            self.assertEqual(order, ['before', 'after', 'before', 'after', 'after', 'before'])
            self.assertEqual(result['summary']['pan']['redraw_p50_us']['medians'], [25, 25])
            run.side_effect = [report().replace('3474', '3475')] + [report()] * 5
            with self.assertRaises(ValueError):
                collect(a, b, 2)


if __name__ == '__main__':
    unittest.main()
