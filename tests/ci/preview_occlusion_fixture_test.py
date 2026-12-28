"""Synthetic Win32 placement reports; no windows, processes or desktop queries."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from preview_comparison_fixture_test import comparison, report


def trial(layout, count=2, elapsed=90):
    data = report(layout, count, elapsed)
    data.update(edge='upper', occlusion_window=layout == 'occluded')
    for row in data['requests']:
        row['occluder_checks'] = 2 if layout == 'occluded' else 0
    return data


class Occlusion(unittest.TestCase):
    def setUp(self):
        self.base = [trial(name) for name in ('single', 'separated', 'covered')]
        self.hidden = trial('occluded')

    def test_occlusion_is_not_a_third_render_target(self):
        result = comparison.compare([self.hidden, *self.base])
        self.assertEqual(result['physical'], 'unverified')
        self.assertEqual(result['edge'], 'upper')
        layouts = result['layouts']
        self.assertEqual(set(layouts), {'single', 'separated', 'covered', 'occluded'})
        self.assertEqual(layouts['occluded']['frames'], 14)
        self.assertEqual(layouts['occluded']['occluder_checks'], 56)
        self.assertIs(layouts['occluded']['occlusion_window'], True)
        self.assertEqual(layouts['occluded']['layout_checks'], layouts['covered']['layout_checks'])
        for name, data in comparison.compare(self.base)['layouts'].items():
            self.assertEqual(data, layouts[name])
            self.assertEqual(data['occluder_checks'], 0)
            self.assertIs(data['occlusion_window'], False)

    def test_complete_sets_and_matching_workloads(self):
        reports = [*self.base, self.hidden]
        for i in range(3):
            self.assertRaises(ValueError, comparison.compare, reports[:i] + reports[i + 1:])
        for bad in (reports + [self.hidden], [*self.base, trial('covered')],
                    [*self.base, trial('occluded', count=3)], [*self.base, dict(self.hidden, windows=3)],
                    [*self.base, dict(self.hidden, edge='lower')]):
            self.assertRaises(ValueError, comparison.compare, bad)
        for data in reports:
            data.pop('edge')
        self.assertRaises(ValueError, comparison.compare, reports)

    def test_require_same_protocol_for_every_request(self):
        legacy = dict(report('covered'), edge='upper')
        for rows in ([*self.base[:2], legacy], [*self.base[:2], legacy, self.hidden]):
            self.assertRaises(ValueError, comparison.compare, rows)
        for layout, flag, checks in (('occluded', True, 2), ('covered', False, 0)):
            reports = [r for r in [*self.base, self.hidden] if r['layout'] != layout]
            for invalid in (not flag, int(flag), None):
                bad = dict(trial(layout), occlusion_window=invalid)
                self.assertRaises(ValueError, comparison.compare, [*reports, bad])
            for invalid in (False, 1, 2 - checks, float(checks), None):
                bad = trial(layout)
                bad['requests'][-1]['occluder_checks'] = invalid
                self.assertRaises(ValueError, comparison.compare, [*reports, bad])
            bad = trial(layout)
            bad['requests'][9].pop('occluder_checks')
            self.assertRaises(ValueError, comparison.compare, [*reports, bad])
        self.hidden['requests'][0]['frames']['c'] = None
        self.assertRaises(ValueError, comparison.compare, [*self.base, self.hidden])
        hidden = trial('occluded')
        hidden['summary']['reload']['slow_native_submit'] = False
        self.assertRaises(ValueError, comparison.compare, [*self.base, hidden])

    def test_cli_outputs_all_layouts_at_strict_tail_boundary(self):
        directory = Path(self.enterContext(TemporaryDirectory()))
        args = [str(directory / r['layout']) for r in [*self.base, self.hidden]]
        for elapsed, code in ((399_999_999, 0), (400_000_000, 1)):
            for path, data in zip(args, [*self.base, trial('occluded', elapsed=elapsed)], strict=True):
                Path(path).write_text(json.dumps(data), 'utf-8')
            with redirect_stdout(StringIO()) as output:
                self.assertEqual(comparison.main(args), code)
            layouts = json.loads(output.getvalue())['layouts']
            self.assertEqual(len(layouts), 4)
            self.assertEqual(layouts['occluded']['slow_ids'], list(range(2, 30)) if code else [])
        with redirect_stderr(StringIO()), self.assertRaises(SystemExit) as error:
            comparison.main(args + args[:1])
        self.assertEqual(error.exception.code, 2)
        path = Path(args[-1])
        path.write_bytes(b'{"occlusion_window":false,' + path.read_bytes()[1:])
        with redirect_stderr(StringIO()), self.assertRaises(SystemExit) as error:
            comparison.main(args)
        self.assertEqual(error.exception.code, 2)


if __name__ == '__main__':
    unittest.main()
