"""Validate Dock snapshots and identify active owners before counting observations."""
import math

if __package__:
    from .dock_manual_placement import validate_window
else:
    from dock_manual_placement import validate_window


def require(condition):
    if not condition:
        raise ValueError('Invalid Dock trace')


def unsigned(n):
    return type(n) is int and 0 <= n < 2**64


def positive(n):
    return type(n) in (float, int) and 0 < n and math.isfinite(n)


def rect(values):
    require(isinstance(values, list) and len(values) == 4)
    require(all(type(x) in (int, float) and math.isfinite(x) for x in values))
    require(min(values[2:]) >= 0)


def observation(s, schema, system):
    displays, windows = s['displays'], s['windows']
    require(isinstance(displays, list) and isinstance(windows, list))
    for d in displays:
        rect(d['work'])
        require(min(d['work'][2:]) > 0 and positive(d['scale']) and positive(d['units']))
    scales, ids, runtimes, captured = {}, set(), set(), set()
    platform_states = set()
    mismatch = False
    for w in windows:
        key, runtime = w['id'], w['runtime']
        require(unsigned(key) and key and key not in ids and unsigned(runtime) and runtime not in runtimes)
        ids.add(key)
        if runtime:
            runtimes.add(runtime)
        require(all(type(w[k]) is bool for k in ('active', 'focused', 'captured', 'dragging', 'presented')))
        validate_window(w, schema, system)
        platform = w['platform_capture']
        require(platform is None or type(platform) is bool)
        require(w['scale'] is None or (w['presented'] and positive(w['scale'])))
        if w['bounds'] is not None:
            rect(w['bounds'])
        if not w['active']:
            require(platform is None)
            require(not (w['captured'] or w['focused'] or w['presented'] or w['dragging'] or w['bounds']))
            continue
        require(runtime)
        platform_states.add(platform)
        # Two windows can disagree about ownership even when both aggregate
        # flags are true. Unknown capture support is not a mismatch.
        mismatch |= platform is not None and platform != w['captured']
        scales[runtime] = w['scale']
        if w['captured']:
            captured.add(runtime)
    require(type(s['layout_valid']) is bool and (s['undo'] is None or type(s['undo']) is bool))
    require(all(unsigned(s[k]) for k in ('generation', 'revision', 'panel_window')))
    require(s['layout_valid'] or not s['panel_window'])
    require(s['preview'] is None or unsigned(s['preview']))
    require((s['records'] is None and s['subscriptions'] is None) or
            (unsigned(s['records']) and unsigned(s['subscriptions'])))
    require((s['document_bytes'] is None and s['undo'] is None) or
            (unsigned(s['document_bytes']) and s['undo'] is not None))
    # Never forward raw lines, display coordinates, or unknown snapshot fields.
    state = {k: s[k] for k in ('panel_window', 'layout_valid', 'undo', 'generation', 'revision',
                               'preview', 'records', 'subscriptions')}
    platform_captured = True if True in platform_states else False if platform_states == {False} else None
    state.update(displays=len(displays), windows=len(windows), captured=bool(captured),
                 platform_captured=platform_captured,
                 presented=sum(w['presented'] for w in windows))
    return state, scales, captured, mismatch


def active_windows(snapshot):
    if not snapshot['layout_valid']:
        return {}
    return {(w['id'], w['runtime']): w for w in snapshot['windows'] if w['active']}


def capture_context(active, mismatch):
    if mismatch or not active:
        return 'ambiguous', None
    owners = {key for key, w in active.items() if w['captured']}
    dragging = {key for key, w in active.items() if w['dragging']}
    if len(owners) > 1 or not dragging <= owners:
        return 'ambiguous', None
    if not owners:
        return 'idle', None
    return ('dragging_with_capture' if dragging else 'captured_only'), next(iter(owners))
