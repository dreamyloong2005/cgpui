"""Summarize one local Dock trace for review. Software GPUs, remote sessions
and cloned outputs cannot establish physical display or input evidence."""
import argparse
import json
import math
from pathlib import Path
import re
import sys

if __package__:
    from .dock_manual_placement import PlacementCounts
    from .dock_manual_round_trips import RoundTripCounts
    from .dock_manual_snapshot import observation, require, unsigned
    from .dock_manual_transitions import TransitionCounts
else:
    from dock_manual_placement import PlacementCounts
    from dock_manual_round_trips import RoundTripCounts
    from dock_manual_snapshot import observation, require, unsigned
    from dock_manual_transitions import TransitionCounts

PREFIX = 'dock.manual '
BACKENDS = {'win32': ('dx12', 'vulkan'), 'x11': ('vulkan',), 'wayland': ('vulkan',), 'cocoa': ('metal',)}
IDENTITY = ('schema', 'backend', 'system', 'software', 'mode', 'physical')


def unique(pairs):
    obj = dict(pairs)
    require(len(obj) == len(pairs))
    return obj


def finite(text):
    number = float(text)
    require(math.isfinite(number))
    return number


def summarize(lines, *, transitions=False, round_trips=False):
    counts = dict(log_records=0, samples=0, elapsed_ms=0, max_displays=0, unknown_display_samples=0,
                  heterogeneous_scales=False, distinct_work_areas=False, mixed_scales_distinct_origins=False,
                  display_count_changes=0,
                  display_decreases=0, display_increases=0, display_decreases_from_capture=0,
                  display_increases_from_capture=0, panel_window_changes=0, capture_releases=0,
                  same_runtime_scale_changes=0, invalid_layout_samples=0, platform_capture_mismatch_samples=0)
    previous = None
    placement = PlacementCounts()
    changes = TransitionCounts() if transitions else None
    trips = RoundTripCounts() if round_trips else None
    ended = False
    for line in lines:
        if not line.startswith(PREFIX):
            require(line.split(maxsplit=1)[:1] != ['dock.manual'])
            continue
        row = json.loads(line[len(PREFIX):], object_pairs_hook=unique, parse_float=finite, parse_constant=finite)
        require(not ended and isinstance(row, dict) and
                row.keys() == {*IDENTITY, 'run_id', 'seq', 'elapsed_ms', 'phase', 'snapshot'})
        require(unsigned(row['seq']) and row['seq'] == counts['log_records'])
        require(unsigned(row['elapsed_ms']) and row['elapsed_ms'] >= counts['elapsed_ms'])
        require(unsigned(row['schema']) and row['schema'] in (2, 3) and row['physical'] == 'unverified')
        require(re.fullmatch('[0-9a-f]{32}', row['run_id']))
        require(type(row['software']) is bool and row['mode'] in ('check', 'observe'))
        require(row['backend'] in BACKENDS[row['system']])
        metadata = {key: row[key] for key in IDENTITY}
        snapshot = row['snapshot']
        current, scales, captured, mismatch = observation(snapshot, row['schema'], row['system'])
        counts['elapsed_ms'] = row['elapsed_ms']
        counts['log_records'] += 1
        ended = row['phase'] == 'end'
        if previous is None:
            require(row['phase'] == 'start')
            # Check the run ID on every record, but never include it in the summary.
            run_id = row['run_id']
            identity = metadata
            counts['first'] = current
        else:
            require(run_id == row['run_id'] and identity == metadata)
            if ended:
                # finish() repeats the final live sample without observing again.
                require(snapshot == previous)
                continue
            require(row['phase'] == 'change' and row['mode'] == 'observe' and snapshot != previous)
            before = counts['final']
            # Empty enumeration means unknown, not a disconnect. Capture is
            # sampled before the transition; it does not establish a cause.
            if before['displays'] and current['displays'] and before['displays'] != current['displays']:
                direction = 'display_decreases' if current['displays'] < before['displays'] else 'display_increases'
                counts['display_count_changes'] += 1
                counts[direction] += 1
                counts[direction + '_from_capture'] += before['captured']
            if before['panel_window'] and current['panel_window']:
                counts['panel_window_changes'] += before['panel_window'] != current['panel_window']
            # A missing runtime cannot attest to a capture release or a new scale.
            if old_capture and not captured and old_capture <= scales.keys():
                counts['capture_releases'] += 1
            counts['same_runtime_scale_changes'] += sum(
                scale != old_scales[k] for k, scale in scales.items() if scale and old_scales.get(k))
        if row['schema'] == 3:
            placement.observe(snapshot['windows'])
        if changes or trips:
            require(row['schema'] == 3)
        if changes:
            changes.observe(snapshot, mismatch)
        if trips:
            trips.observe(snapshot, mismatch)
        outputs = snapshot['displays']
        counts['max_displays'] = max(counts['max_displays'], len(outputs))
        counts['unknown_display_samples'] += not outputs
        mixed = len({d['scale'] for d in outputs}) > 1
        counts['heterogeneous_scales'] |= mixed
        counts['distinct_work_areas'] |= len({tuple(d['work']) for d in outputs}) > 1
        counts['mixed_scales_distinct_origins'] |= mixed and len({tuple(d['work'][:2]) for d in outputs}) > 1
        counts['invalid_layout_samples'] += not current['layout_valid']
        counts['platform_capture_mismatch_samples'] += mismatch
        counts['samples'] += 1
        counts['final'] = current
        previous, old_scales, old_capture = snapshot, scales, captured
    require(ended)
    if changes:
        counts['transitions'] = changes.summary()
    if trips:
        counts['round_trips'] = trips.summary()
    if identity['schema'] == 3:
        counts['placement'] = placement.counts
        for key in ('first', 'final'):
            counts[key] = {k: v for k, v in counts[key].items() if k not in ('panel_window', 'preview')}
    scope = 'preflight_only' if identity['mode'] == 'check' else 'observation_only'
    return dict(**identity, **counts, scope=scope, manual_review='pending')


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('log', type=Path)
    parser.add_argument('--transitions', action='store_true',
                        help='include schema 3 scale gaps, display transitions and capture cleanup observations')
    parser.add_argument('--round-trips', action='store_true',
                        help='correlate schema 3 panel departures, floating scale changes and returns')
    options = parser.parse_args(argv)
    path = options.log
    try:
        require(path.is_file())
        with path.open(encoding='utf-8-sig') as lines:
            report = summarize(lines, transitions=options.transitions, round_trips=options.round_trips)
    except (OSError, ValueError, TypeError, KeyError, RecursionError, OverflowError):
        print('Expected one complete, consistent dock.manual trace in a local UTF-8 file.', file=sys.stderr)
        return 2
    print(json.dumps(report, sort_keys=True))
    return 0


if __name__ == '__main__':
    sys.exit(main())
