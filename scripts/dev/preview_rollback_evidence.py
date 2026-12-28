"""Check decoded rollback receipts in live assertion order, without replaying input."""
from math import isfinite

from preview_case import DEFAULT_SLIDER, NARROW_SLIDER
from preview_rollback_case import COLOR_COLUMN


def _integer(value, minimum=0):
    if type(value) is not int or not minimum <= value < 2**64:
        raise ValueError
    return value


def check_pair(n, row, frames):
    if n == 8:
        pos = row['diagnostic']
        if pos.keys() != {'line', 'column'}:
            raise ValueError
        position = _integer(pos['line']), _integer(pos['column'])
        if _integer(row['revision']) != 6:
            return 'wrong-revision'
        if position != (1, COLOR_COLUMN):
            return 'missing-diagnostic'
        return None
    updated = row['frames']
    if updated.keys() != frames.keys():
        raise ValueError
    deltas = [_integer(updated[w], 1) - frames[w] for w in 'ab']
    if row['verb'] == 'reload':
        if _integer(row['revision']) != (15 if n == 15 else 6) or min(deltas) < int(n != 7):
            return 'reload-not-confirmed'
    elif min(deltas) < 0:
        return 'stale-frame'
    frames.update(updated)


def dispatch(row, previous):
    event = row['event']
    sequence = _integer(event['sequence'], 1)
    if (event.keys() != {'sequence', 'kind', 'target', 'consumed', 'cancelled'}
            or sequence <= previous or event['target'] != row['key'] or event['kind'] != 'keyboard_key'
            or event['consumed'] is not True or event['cancelled'] is not False):
        raise ValueError
    return sequence


def _rect(box):
    if (not isinstance(box, list) or len(box) != 4
            or not all(type(x) is float and isfinite(x) for x in box) or min(box[2:]) <= 0):
        raise ValueError
    return tuple(box)


def check_tree(n, row, frame, value):
    tree = row['tree']
    if (tree.keys() != {'frame', 'revision', 'percent', 'focused', 'viewport', 'dpi', 'root', 'bar', 'slider'}
            or _integer(tree['root']) != 0 or _integer(tree['percent']) > 100
            or type(tree['focused']) is not bool or (row['verb'] == 'act' and not tree['focused'])):
        raise ValueError
    bar, slider = _rect(tree['bar']), _rect(tree['slider'])
    revision = _integer(tree['revision'])
    if _integer(tree['frame'], 1) < frame + int(row['verb'] == 'act'):
        return 'stale-frame'
    if revision != (0 if n < 6 else 6 if n < 15 else 15):
        return 'wrong-revision'
    if tree['focused'] != (n > 3):
        return 'slider-state'
    if tree['percent'] != value:
        return 'step-mismatch' if 'expected_percent' in row else 'slider-state'
    if bar != (150, 96, 100, 20) or slider != (NARROW_SLIDER if revision == 6 else DEFAULT_SLIDER):
        return 'layout'
