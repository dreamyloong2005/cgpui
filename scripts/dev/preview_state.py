"""Versioned, process-independent state for the two default Progress previews."""

_SLIDER = 'demo/slider'
_TREE = {'frame', 'revision', 'viewport', 'dpi', 'percent', 'focused', 'root', 'demo/bar', _SLIDER}


def _frame(fields):
    # Geometry and frame identity were validated by the CG1 client. Refuse
    # an edited layout rather than silently transferring a different control.
    if (type(fields) is not dict or fields.keys() != _TREE
            or any(type(v) is not str for v in fields.values())
            or fields['revision'] != '0' or fields['root'] != '0' or fields['focused'] not in ('0', '1')):
        raise ValueError('Expected a default Progress slider frame')
    text = fields['percent']
    if (not 1 <= len(text) <= 3 or not text.isascii() or not text.isdecimal()
            or text != str(int(text)) or int(text) > 100):
        raise ValueError('Invalid Progress percentage')
    return dict(percent=int(text), focus=_SLIDER if fields['focused'] == '1' else None)


def from_frames(a, b):
    """Export only registered values and logical focus, never runtime IDs."""
    return dict(scene='progress', schema=1, a=_frame(a), b=_frame(b))


def _version(value):
    if type(value) is not int or value not in (1, 2):
        raise ValueError('Unknown Progress schema')
    return value


def _window(row, source, target):
    key = 'percent' if source == 1 else 'fraction'
    allowed = {key, 'focus'}
    if source == 1:
        allowed.add('legacy_hint')
    if type(row) is not dict or key not in row or not row.keys() <= allowed:
        raise ValueError('Invalid Progress window fields')
    focus = row.get('focus')
    if focus is not None and (type(focus) is not str or focus != _SLIDER):
        raise ValueError('Unknown Progress focus key')
    value = row[key]
    if source == 1:
        if type(value) is not int or not 0 <= value <= 100:
            raise ValueError('Expected integer Progress percentage')
        if 'legacy_hint' in row and type(row['legacy_hint']) is not bool:
            raise ValueError('Invalid legacy Progress hint')
        if target == 1:
            return dict(row, focus=focus)
        return dict(fraction=value / 100, focus=focus)

    # The registered slider has integer steps. Compare back to the canonical
    # fraction, not (value * 100).is_integer(), which would reject e.g. 0.29.
    if type(value) not in (int, float) or not 0 <= value <= 1:
        raise ValueError('Expected finite normalized Progress fraction')
    fraction = round(value * 100) / 100
    if fraction != value:
        raise ValueError('Lossy Progress fraction')
    return dict(fraction=fraction, focus=focus)


def migrate(state, version, *, report=None):
    """Return a validated copy. Optionally append value-free notices after both windows validate."""
    if report is not None and type(report) is not list:
        raise ValueError('Expected a list for Progress migration notices')
    if (type(state) is not dict or state.keys() != {'scene', 'schema', 'a', 'b'}
            or type(state['scene']) is not str or state['scene'] != 'progress'):
        raise ValueError('Invalid Progress snapshot')
    source = _version(state['schema'])
    if _version(version) < source:
        raise ValueError('Unsupported Progress downgrade')
    result = dict(scene='progress', schema=version,
                  a=_window(state['a'], source, version),
                  b=_window(state['b'], source, version))
    if report is not None:
        notices = []
        for name in ('a', 'b'):
            if 'focus' not in state[name]:
                notices.append(f'{name}.focus:defaulted')
            if 'legacy_hint' in state[name] and 'legacy_hint' not in result[name]:
                notices.append(f'{name}.legacy_hint:dropped')
        report.extend(notices)
    return result


def wire(state):
    """Only the two slider values and focus keys belong in the startup payload."""
    if type(state) is not dict:
        raise ValueError('Invalid Progress snapshot')
    snapshot = migrate(state, state.get('schema'))
    version = snapshot['schema']
    parts = [f'v{version}']
    for name in ('a', 'b'):
        row = snapshot[name]
        value = str(row['percent']) if version == 1 else format(row['fraction'], '.2f')
        parts.extend((value, row['focus'] or '-'))
    return ' '.join(parts)
