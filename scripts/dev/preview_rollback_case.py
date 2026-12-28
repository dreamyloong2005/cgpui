"""Observe both windows after a rejected policy change. No readback grant."""
from hashlib import sha256

from preview_case import DEFAULT_SLIDER, ProgressCase, require

SCENE = 'progress-reload-rollback-v1'
FINE = ('{"schema":1,"scene":"progress","theme":{"spacing":{"demo.gap":20}},'
        '"layout":{"demo/slider":{"width":128,"action":"fine-adjust"}}}')
# Parse a valid change of policy and geometry before the invalid color.
INVALID = ('{"schema":1,"scene":"progress","layout":{"demo/slider":{"width":200,"action":"adjust"}},'
           '"parameters":{"fill":"oops"}}')
# JsonCursor reports the next column after reading the bad color token.
COLOR_COLUMN = INVALID.index('"oops"') + len('"oops"') + 1
RESET = '{"schema":1,"scene":"progress"}'
RESOURCES = {6: 'fine-adjust-width128', 7: 'repeat-fine-adjust', 8: 'reject-invalid-fill', 15: 'restore-defaults'}


def recipe(system, backend, step):
    if type(step) is not int or step not in (5, 50):
        raise ValueError
    patches = '\n'.join((FINE, FINE, INVALID, RESET))
    return dict(scene=SCENE, system=system, backend=backend, expected_step=step,
                resource_sha256=sha256(patches.encode('ascii')).hexdigest(), seed=0,
                theme='progress-gap20-reset', font_sha256=None, oracle='two-window-live-step-v1')


def _verify(case, step):
    # Check both trees before dispatch: focusing a slider can mask lost focus.
    case.observe('tree', 'a', 75, focused=True)
    case.observe('tree', 'b', 25, focused=True)
    for window, direction, expected in [('a', 'left', 75-step), ('a', 'right', 75),
                                        ('b', 'right', 25+step), ('b', 'left', 25)]:
        case.observe('act', window, expected, f'demo/slider {direction} trace',
                     key='demo/slider', direction=direction, expected_percent=expected)


def exercise(client, report, previous, output):
    case = ProgressCase(client, report, previous)
    case.start()
    case.reload(FINE, RESOURCES[6])
    case.reload(FINE, RESOURCES[7], repeat=True)
    reply = case.call('reload', 'a', INVALID, expected_status='rejected', resource=RESOURCES[8])
    revision = int(reply.fields['revision'])
    position = {k: int(reply.fields[k]) for k in ('line', 'column')}
    case.steps[-1].update(revision=revision, diagnostic=position)
    require(revision == case.revision, 'wrong-revision')
    require(position == dict(line=1, column=COLOR_COLUMN), 'missing-diagnostic')
    _verify(case, report['recipe']['expected_step'])
    case.reload(RESET, RESOURCES[15], slider=DEFAULT_SLIDER)
    _verify(case, 50)
    case.finish()
