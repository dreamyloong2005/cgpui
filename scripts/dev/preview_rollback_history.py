"""Recognize a state-only failure prefix; never dispatch from recorded steps."""
from preview_client import STATUS
from preview_rollback_case import RESOURCES
from preview_rollback_evidence import check_pair, check_tree, dispatch

INTERRUPTIONS = {'deadline', 'session-error', 'invalid-receipt'}
EVIDENCE = {'frames', 'tree', 'event', 'diagnostic', 'revision'}


def _request(n, row, values):
    if n in (1, 22):
        verb, window = 'windows', None
    elif n in RESOURCES:
        verb, window = 'reload', 'a'
    else:
        verb = 'tree' if n in (2, 3, 9, 10, 16, 17) else 'act'
        window = 'a' if n in (2, 5, 9, 11, 12, 16, 18, 19) else 'b'
        if verb == 'act':
            direction = 'left' if n in (4, 11, 14, 18, 21) else 'right'
            if row['key'] != 'demo/slider' or row['direction'] != direction:
                raise ValueError
    if (type(row['id']) is not int or row['id'] != n or 'comparison' in row
            or (row['verb'], row['window']) != (verb, window)
            or ('resource' in row) != (n in RESOURCES) or row.get('resource') != RESOURCES.get(n)
            or (verb != 'act' and ('key' in row or 'direction' in row))
            or ('expected_percent' in row) != (verb == 'act' and n >= 11)
            or ('expected_percent' in row and (type(row['expected_percent']) is not int
                                               or row['expected_percent'] != values[n]))):
        raise ValueError
    return verb, window


def check_history(old, failures):
    group, steps, failure = old['group'], old['steps'], old['failure']
    allowed = (failures - {'pixel-mismatch'}) | {'step-mismatch', 'unexpected-acceptance', 'missing-diagnostic'}
    interruption = old.get('interruption')
    windows = {row['window'] for row in steps if 'tree' in row}
    if (old['output'] != 'state-only' or old['tier'] != 'T2' or old['input'] != 'TestContext'
            or old['physical'] != 'unverified' or failure not in allowed
            or old['clean_exit'] is not (interruption is None)
            or (interruption is not None and interruption not in INTERRUPTIONS)
            or group.keys() != {'device'} | windows):
        raise ValueError
    frames = dict(a=1, b=1)
    sequence = 0
    fine = old['recipe']['expected_step']
    values = {2: 25, 3: 75, 4: 25, 5: 75, 9: 75, 10: 25, 11: 75-fine, 12: 75, 13: 25+fine, 14: 25,
              16: 75, 17: 25, 18: 25, 19: 75, 20: 75, 21: 25}
    for n, row in enumerate(steps, 1):
        verb, window = _request(n, row, values)
        status, fields = row['status'], EVIDENCE & row.keys()
        if status != ('rejected' if n == 8 else 'ok'):
            if fields or (status == 'rejected' and verb != 'reload'):
                raise ValueError
            if status == 'unconfirmed' and interruption:
                reason = interruption
            elif status in STATUS:
                reason = 'unexpected-acceptance' if status == 'ok' else status
            else:
                raise ValueError
        elif verb in ('windows', 'reload'):
            if fields != ({'frames'} if verb == 'windows' else {'revision', 'diagnostic' if n == 8 else 'frames'}):
                raise ValueError
            reason = check_pair(n, row, frames)
        elif not fields:
            # Both checks stop before the client exports a tree or event.
            # A decoded trace has a positive counter, so the first dispatch cannot regress.
            repeated = verb == 'act' and sequence > 0 and failure == 'unconfirmed-dispatch'
            reason = 'unconfirmed-dispatch' if repeated else 'unexpected-tree'
        else:
            if fields != ({'tree', 'event'} if verb == 'act' else {'tree'}):
                raise ValueError
            if verb == 'act':
                sequence = dispatch(row, sequence)
            reason = check_tree(n, row, frames[window], values[n])
            frames[window] = row['tree']['frame']
        if n == 22 and reason is None:
            reason = interruption  # All assertions passed, but child teardown failed.
        if reason != (failure if n == len(steps) else None):
            raise ValueError
