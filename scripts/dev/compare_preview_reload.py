"""Compare a complete Win32 P0 layout set for one backend. No builds or live processes."""
import argparse
import json
from pathlib import Path

import preview_session  # Same test-support import path as measure_preview_reload.
import benchmark_evidence as evidence
from preview_layout_probe import BASE_LAYOUTS, LAYOUTS, require_desktop
from preview_reload_trace import STAGES, TAIL_NS, summarize


def workload(count, single):
    b = 'a' if single else 'b'
    pair = [('tree', 'a'), ('tree', b)]
    moves = [('act', 'a')] * 2 + [('act', b)] * 2
    return [('act', 'a'), ('act', b)] + (pair + [('reload', 'a')] + pair * 2 + moves + pair) * count


def integer(value, low=0):
    if type(value) is not int or not low <= value < 2**64:
        raise ValueError('Expected unsigned integer counter')
    return value


def frame_check(frame, host):
    stages = frame['stages_ns']
    if (integer(frame['count']) != 1 or set(stages) != set(STAGES)
            or not 0 < sum(map(integer, stages.values())) == integer(frame['total_ns'])
            <= integer(frame['first_callback_ns']) <= host
            or not 0 < integer(frame['native_submit_ns']) <= integer(frame['submit_bracket_ns'])
            <= stages['queue_submission'] or integer(frame['submit_cpu_ns']) % 100):
        raise ValueError('Inconsistent Win32 submission or frame')


def check(report):
    rows = report['requests']
    single = report['layout'] == 'single'
    current = 'occlusion_window' in report
    expected_checks = 2 if report['layout'] == 'occluded' else 0
    windows = {'a'} if single else {'a', 'b'}
    count = integer(report['summary']['reload']['count'], 2)
    if count > 200 or integer(report['windows']) != len(windows) or len(rows) != 2 + 13 * count:
        raise ValueError('Incomplete workload')
    frames, checks = [], []
    for n, (row, request) in enumerate(zip(rows, workload(count, single), strict=True), 2):
        if current != ('occluder_checks' in row) or (current and integer(row['occluder_checks']) != expected_checks):
            raise ValueError(f'Unexpected occlusion checks at {n}')
        if (integer(row['id']) != n or (row['verb'], row['window']) != request
                or set(row['frames']) != windows or len(row['layout_checks_ns']) != 2
                or not integer(row['polls']) or integer(row['first_poll_ns'], 1) > integer(row['host_ns'])
                or integer(row['elapsed_ns']) != row['host_ns'] + integer(row['outside_host_ns'])
                or sum(integer(c, 1) for c in row['layout_checks_ns']) > row['outside_host_ns']):
            raise ValueError(f'Unexpected request or boundary checks at {n}')
        checks.extend(row['layout_checks_ns'])
        for alias, frame in row['frames'].items():
            expected = request[0] == 'reload' or request == ('act', alias)
            if (frame is not None) != expected:
                raise ValueError(f'Missing or extra presentation at {n}')
            if frame is not None:
                frame_check(frame, row['host_ns'])
                frames.append(frame)
    layout = dict(samples=len(checks), total_ns=sum(checks), peak_ns=max(checks))
    groups = {}
    for verb in ('reload', 'act', 'tree'):
        group = [r for r in rows if r['verb'] == verb]
        groups[verb] = summarize(group)
        groups[verb]['slow_native_submit'] = sum(
            any(f and f['native_submit_ns'] >= TAIL_NS for f in r['frames'].values()) for r in group)
    evidence.same(groups, report['summary'], 'summary')
    evidence.same(layout, report['layout_checks'], 'layout checks')
    return dict(requests=len(rows), frames=len(frames), layout_checks=layout, reload=groups['reload']['client'],
                slow_ids=[r['id'] for r in rows if r['elapsed_ns'] >= TAIL_NS],
                max_request_ns=max(r['elapsed_ns'] for r in rows),
                max_native_ns=max(f['native_submit_ns'] for f in frames),
                cpu_zero=sum(not f['submit_cpu_ns'] for f in frames),
                cpu_over_bracket=sum(f['submit_cpu_ns'] > f['submit_bracket_ns'] for f in frames))


def compare(reports):
    current = len(reports) == 4 or any('occlusion_window' in r for r in reports)
    required = set(LAYOUTS) if len(reports) == 4 else set(BASE_LAYOUTS)
    if len(reports) != len(required) or {r['layout'] for r in reports} != required:
        raise ValueError('Supply single, separated and covered exactly once, optionally with occluded')
    if len({'edge' in r for r in reports}) != 1:
        raise ValueError('Do not mix fixed-placement and selectable-edge reports')
    identity = None
    results = {}
    for r in reports:
        if current != ('occlusion_window' in r) or (current and (
                'edge' not in r or r['occlusion_window'] is not (r['layout'] == 'occluded'))):
            raise ValueError('Incomplete or incompatible occlusion reports')
        if (r['system'] != 'win32' or r['backend'] not in preview_session.BACKENDS['win32']
                or r['software'] is not False or not r['adapter'] or not r['mcpp'] or not r['triple']
                or r['native_submit'] is not True or r['thread_cpu'] is not True
                or (r['level'], r['input'], r['physical']) != ('T2', 'injected', 'unverified')
                or len(r['desktop']) != 2 or integer(r['gap_us']) > 100_000):
            raise ValueError('Expected controlled native hardware runs with thread CPU')
        for snapshot in r['desktop']:
            require_desktop(snapshot)
            if integer(snapshot['ac_line']) != 1:
                raise ValueError('Require AC power at both boundaries')
        # Earlier controlled reports had a single fixed lower-edge placement.
        run = {key: r[key] for key in ('backend', 'adapter', 'mcpp', 'triple', 'gap_us')}
        run['edge'] = r.get('edge', 'lower')
        if run['edge'] not in ('upper', 'lower'):
            raise ValueError('Unexpected layout edge')
        run['count'] = r['summary']['reload']['count']
        if identity and identity != run:
            raise ValueError('Unmatched layout edge, device, build or workload')
        identity = run
        results[r['layout']] = check(r)
        if current:
            results[r['layout']].update(occlusion_window=r['occlusion_window'],
                                        occluder_checks=sum(row['occluder_checks'] for row in r['requests']))
    return dict(**identity, level='T2', input='injected', physical='unverified', layouts=results)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('reports', type=Path, nargs='+')
    args = parser.parse_args(argv)
    if len(args.reports) not in (3, 4):
        parser.error('Expected three or four layout reports')
    try:
        if any(path.stat().st_size > 4 * 1024 * 1024 for path in args.reports):
            raise ValueError('Report exceeds 4 MiB')
        result = compare([evidence.read(path) for path in args.reports])
    except (OSError, ValueError, TypeError, AttributeError, KeyError, RuntimeError) as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2))
    return int(any(row['slow_ids'] for row in result['layouts'].values()))


if __name__ == '__main__':
    raise SystemExit(main())
