"""Key replacement and focus retirement. Only the final, non-editable B is captured."""
from hashlib import sha256

from preview_case import ProgressCase, require
from preview_slider import check_slider

SCENE = 'progress-retire-slider-v1'
SWAP = ('{"schema":1,"scene":"progress","controls":{"key":"demo/controls","type":"row","gap":8,'
        '"children":[{"key":"demo/value","type":"slider"},{"key":"demo/slider","type":"number"}]}}')
SINGLE = ('{"schema":1,"scene":"progress","controls":{"key":"demo/controls","type":"row","gap":8,'
          '"children":[{"key":"demo/slider","type":"slider"}]},"layout":{"demo/slider":{"width":128}}}')


def recipe(system, backend, fill):
    return dict(scene=SCENE, system=system, backend=backend, expected_fill=fill,
                resource_sha256=sha256((SWAP + '\n' + SINGLE).encode('ascii')).hexdigest(), seed=0,
                theme='progress-default', font_sha256=None, oracle='retired-slider-band-rgba8-v1')


def geometry(tree, *, single):
    if single:
        return tree['slider'] == tree['controls'] == [136, 148, 128, 24] and 'number_bounds' not in tree
    return (tree['controls'] == [64, 148, 272, 24] and tree['slider'] == [64, 148, 200, 24]
            and tree['number_bounds'] == [272, 148, 64, 24])


def valid_history(steps):
    """A comparison requires a completed swap, followed by removal of the number editor."""
    for pos, children in ((6, 'demo/value:slider,demo/slider:number'), (8, 'demo/slider:slider')):
        step, update = steps[pos], steps[pos - 1]
        tree = step['tree']
        if (step['window'] != 'b' or tree['revision'] != pos or update['revision'] != pos
                or tree['children'] != children or tree['editing'] is not False or tree['focused'] is not False
                or tree['percent'] != 25 or not geometry(tree, single=pos == 8)
                or tree['frame'] < update['frames']['b'] + int(pos == 8)):
            return False
    return steps[7]['frames']['b'] > steps[6]['tree']['frame'] and steps[7]['frames']['a'] > steps[5]['frames']['a']


def exercise(client, report, previous, output):
    case = ProgressCase(client, report, previous)
    case.start()
    case.reload(SWAP, 'replace-focused-slider-with-number')
    case.observe('tree', 'b', 25, children='demo/value:slider,demo/slider:number')
    require(geometry(case.steps[-1]['tree'], single=False), 'layout')
    case.reload(SINGLE, 'retire-number-restore-width128')
    reply = case.observe('capture', 'b', 25, children='demo/slider:slider')
    require(geometry(case.steps[-1]['tree'], single=True), 'layout')
    fill = report['recipe']['expected_fill']
    comparison = check_slider(reply, tuple(bytes.fromhex(fill)), output)
    case.steps[-1]['comparison'] = dict(**comparison, fill=fill, track='3E4D63', thumb='EDF2FF',
                                       background='141A28', alpha='opaque')
    require(not comparison['mismatched'], 'pixel-mismatch')
    case.finish()
