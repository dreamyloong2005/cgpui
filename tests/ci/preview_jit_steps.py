"""H7 workload: the same two Progress policies and two-window assertions for every path."""
from math import ceil

from preview_rebuild_probe import _act
from preview_source_probe import DIRECT, _entry

POLICIES = {5: b'constexpr bool policy = true;\n', 50: b'constexpr bool policy = false;\n'}


def configure(app):
    main = app / 'preview.cpp'
    text = _entry(main.read_text(encoding='utf-8'))
    marker = 'auto child = std::make_unique<lab::Progress>();'
    if text.count(marker) != 1:
        raise ValueError('Expected a single Progress child')
    main.write_text(text.replace(marker, marker + '\n    child->set_layout({.fine_adjust = fine});'),
                    encoding='utf-8')
    (app / 'step.hpp').write_text(DIRECT, encoding='utf-8')
    policy = app / 'policy.hpp'
    policy.write_bytes(POLICIES[50])
    return policy


def read_step(policy):
    # No saved bytes enter the JIT. It builds only fixed local expressions.
    data = policy.read_bytes()
    for step, program in POLICIES.items():
        if data == program:
            return step
    raise ValueError('Unknown Progress policy')


def verify_step(run, step):
    # H4 snapshots deliberately reject edited layouts. Inspect the live CG1
    # frames after H3/H7 instead of broadening the export contract.
    frames(run.client)
    for window, start, move, undo in [('a', 75, 'left', 'right'), ('b', 25, 'right', 'left')]:
        _act(run, window, move, start + (step if move == 'right' else -step))
        _act(run, window, undo, start)
    frames(run.client)


def frames(client):
    pair = [client.call('tree', alias) for alias in ('a', 'b')]
    if any(r.status != 'ok' for r in pair) or pair[0].fields['revision'] != pair[1].fields['revision']:
        raise RuntimeError('Missing common revision')
    for reply, percent in zip(pair, ('75', '25')):
        fields = reply.fields
        if fields['percent'] != percent or fields['focused'] != '1' or 'demo/slider' not in fields:
            raise RuntimeError('Both slider values and focus must survive the transition')
    return tuple(int(r.fields['frame']) for r in pair), int(pair[0].fields['revision'])


def apply(client, step, before):
    if type(step) is not int or step not in POLICIES:
        raise ValueError('Unregistered action')
    action = 'fine-adjust' if step == 5 else 'adjust'
    config = '{"schema":1,"scene":"progress","layout":{"demo/slider":{"action":"' + action + '"}}}'
    reply = client.call('reload', 'a', config)
    if (reply.status != 'ok' or int(reply.fields['revision']) != reply.number or
            int(reply.fields['frame']) <= before[0] or int(reply.fields['other']) <= before[1]):
        raise RuntimeError('Both Progress frames must present this action')
    return reply.number


def timing(samples):
    if not samples or any(type(t) is not int or t <= 0 for t in samples):
        raise ValueError('Expected positive wall time samples')
    ordered = sorted(samples)
    return dict(samples_ns=samples, p50_ns=ordered[ceil(len(samples) * .50) - 1],
                p95_ns=ordered[ceil(len(samples) * .95) - 1])


def through_ready(phases):
    # H4 verification, activation and retirement occur AFTER both first presents.
    required = ('build_stage', 'export', 'migration', 'checkpoint', 'launch_to_ready')
    return sum(phases[key] for key in required)
