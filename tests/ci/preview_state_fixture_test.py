"""H4/H6: only Progress business data survives a new process."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
from preview_state import from_frames, migrate, wire


def frame(percent='75', focused='1'):
    return {'frame': '5', 'revision': '0', 'viewport': '400,240', 'dpi': '1.25',
            'percent': percent, 'focused': focused, 'root': '0',
            'demo/bar': '150,96,100,20', 'demo/slider': '100,148,200,24'}


def snapshot():
    return {'scene': 'progress', 'schema': 1,
            'a': {'percent': 75, 'focus': 'demo/slider'}, 'b': {'percent': 25, 'focus': None}}


class ProgressStateTests(unittest.TestCase):
    def test_export_only_value_and_stable_focus_key(self):
        a, b = frame(), frame('25', '0')
        state = from_frames(a, b)
        a['percent'] = '42'
        b.clear()
        self.assertEqual(state, snapshot())
        self.assertEqual(wire(state), 'v1 75 demo/slider 25 -')
        self.assertEqual(wire(migrate(state, 2)), 'v2 0.75 demo/slider 0.25 -')

    def test_export_rejects_modified_layout_or_invalid_data_in_either_window(self):
        for update in ({'revision': '1'}, {'demo/controls': '0,0,20,20'}, {'children': '-'},
                       {'editing': '1'}, {'root': '1'}, {'focused': '2'}, {'focused': True},
                       {'frame': 5}, {'percent': '101'}, {'percent': '07'}, {'percent': '７'},
                       {'percent': '7.5'}, {'percent': '-1'}, {'percent': '25\n'}, {'id': '4'}):
            with self.subTest(update=update):
                for args in ((frame() | update, frame()), (frame(), frame() | update)):
                    with self.assertRaises(ValueError):
                        from_frames(*args)
        for key in frame():
            incomplete = frame()
            del incomplete[key]
            with self.subTest(missing=key), self.assertRaises(ValueError):
                from_frames(frame(), incomplete)

    def test_migration_defaults_removes_legacy_and_never_aliases_input(self):
        state = snapshot()
        del state['a']['focus']
        state['b']['legacy_hint'] = False
        before = deepcopy(state)
        unchanged = migrate(state, 1)
        self.assertFalse(unchanged['b']['legacy_hint'])
        self.assertIsNone(unchanged['a']['focus'])
        unchanged['b'].clear()
        converted = migrate(state, 2)
        self.assertEqual(converted, {'scene': 'progress', 'schema': 2,
                                    'a': {'fraction': 0.75, 'focus': None},
                                    'b': {'fraction': 0.25, 'focus': None}})
        self.assertEqual(state, before)
        again = migrate(converted, 2)
        self.assertEqual(again, converted)
        again['a'].clear()
        self.assertEqual(converted['a']['fraction'], 0.75)
        with self.assertRaises(ValueError):
            migrate(converted, 1)

    def test_report_appends_only_defaulted_and_dropped_fields_in_window_order(self):
        report = ['earlier']
        state = snapshot()
        migrate(state, 2, report=report)
        self.assertEqual(report, ['earlier'])  # Explicit null focus is not a default.
        for name in ('a', 'b'):
            del state[name]['focus']
            state[name]['legacy_hint'] = name == 'b'
        migrate(state, 1, report=report)
        self.assertEqual(report, ['earlier', 'a.focus:defaulted', 'b.focus:defaulted'])
        report.clear()
        converted = migrate(state, 2, report=report)
        self.assertEqual(report, ['a.focus:defaulted', 'a.legacy_hint:dropped',
                                  'b.focus:defaulted', 'b.legacy_hint:dropped'])
        report.clear()
        del converted['b']['focus']
        migrate(converted, 2, report=report)
        self.assertEqual(report, ['b.focus:defaulted'])

    def test_report_unchanged_when_second_window_is_invalid(self):
        report = ['earlier']
        state = snapshot()
        del state['a']['focus']
        state['a']['legacy_hint'] = True
        state['b']['percent'] = -1
        with self.assertRaises(ValueError):
            migrate(state, 2, report=report)
        self.assertEqual(report, ['earlier'])
        with self.assertRaises(ValueError):
            migrate(snapshot(), 2, report={})

    def test_all_integer_percentages_round_trip_without_fractional_loss(self):
        for n in range(101):
            state = from_frames(frame(str(n), '0'), frame(str(100 - n)))
            v2 = migrate(state, 2)
            self.assertEqual(wire(v2), f'v2 {n / 100:.2f} - {(100 - n) / 100:.2f} demo/slider')
            self.assertEqual(migrate(v2, 2), v2)
        v2['a']['fraction'] = -0.0
        self.assertEqual(wire(v2), 'v2 0.00 - 0.00 demo/slider')

    def invalid(self, state):
        for fn in (wire, lambda s: migrate(s, 2)):
            with self.assertRaises(ValueError):
                fn(state)

    def test_unknown_schema_shapes_keys_and_malformed_focus_are_rejected(self):
        for version in (0, 3, True, 1.0, None, '2', []):
            with self.subTest(version=version):
                self.invalid(snapshot() | {'schema': version})
                with self.assertRaises(ValueError):
                    migrate(snapshot(), version)
        for state in (None, {}, [], snapshot() | {'scene': 'unknown'}, snapshot() | {'token': 'x'},
                      snapshot() | {'a': None}, snapshot() | {'b': []}):
            self.invalid(state)
        for key in snapshot():
            state = snapshot()
            del state[key]
            self.invalid(state)
        for update in ({'legacy_hint': 1}, {'legacy_hint': None}, {'focus': False},
                       {'focus': []}, {'focus': 'demo/value'}, {'focus': 'demo/slider\n'},
                       {'focus': '-'}, {'ime': 'draft'}, {'fraction': 0.75}):
            state = snapshot()
            state['a'].update(update)
            self.invalid(state)
        v2 = migrate(snapshot(), 2)
        v2['b']['legacy_hint'] = False
        self.invalid(v2)

    def test_invalid_values_never_round_or_clamp(self):
        for version, key, invalid in ((1, 'percent', [75.0, 101, -1, '75']),
                                      (2, 'fraction', [0.755, 0.7500000000000001, 2, -0.01, '0.75'])):
            state = migrate(snapshot(), version)
            del state['b'][key]
            self.invalid(state)
            for value in invalid + [None, False, True, [], {}, float('inf'), float('nan'), 10**500]:
                state['b'][key] = value
                with self.subTest(version=version, value=value):
                    self.invalid(state)


if __name__ == '__main__':
    unittest.main()
