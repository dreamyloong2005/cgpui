"""Deterministic CG1 Progress recipe. Never dispatch a step read from a report."""
from hashlib import sha256

from preview_bar import check_bar
from preview_case import ProgressCase, require

PATCH = ('{"schema":1,"scene":"progress","theme":{"spacing":{"demo.gap":20}},'
         '"parameters":{"fill":"#40C080"},"layout":{"demo/slider":{"width":128}}}')


def recipe(system, backend, fill):
    return dict(scene='progress-twin-bar-v1', system=system, backend=backend, expected_fill=fill,
                resource_sha256=sha256(PATCH.encode('ascii')).hexdigest(), seed=0,
                theme='progress-default-to-gap20', font_sha256=None, oracle='opaque-rect-rgba8-v1')


def exercise(client, report, previous, output):
    case = ProgressCase(client, report, previous)

    def capture(window, percent):
        reply = case.observe('capture', window, percent)
        fill = report['recipe']['expected_fill'] if case.revision else '00FF00'
        comparison = check_bar(reply, tuple(bytes.fromhex(fill)), output)
        case.steps[-1]['comparison'] = dict(**comparison, fill=fill, track='0000FF', alpha='opaque')
        require(not comparison['mismatched'], 'pixel-mismatch')

    case.start()
    frame = case.frames['a']
    case.observe('wait', 'a', 75, f'{frame} 75', minimum_frame=frame, percent=75)
    capture('a', 75)
    case.reload(PATCH, 'gap20-fill40C080-width128')
    capture('a', 75)
    capture('b', 25)
    case.finish()
