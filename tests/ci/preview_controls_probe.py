"""Exercise the opt-in Progress controls after the fixed CG1 scene checks."""
import json

from preview_client import coordinates
from preview_slider_probe import sample_slider


def config(*children, column=False, layout=None):
    controls = dict(key='demo/controls', type='column' if column else 'row', gap=12 if column else 8,
                    children=[dict(key=key, type=role) for key, role in children])
    patch = dict(schema=1, scene='progress', controls=controls)
    if layout is not None:
        patch['layout'] = layout
    return json.dumps(patch, separators=(',', ':'))


def center(bounds):
    x, y, w, h = coordinates(bounds, 4)
    return f'{int(x + w/2)} {int(y + h/2)}'


def exercise_controls(client, expect, require):
    def install(text, children, focused):
        revision = expect(client, 'reload', arg=text).number
        for alias, percent in [('a', 75), ('b', 25)]:
            tree = expect(client, 'tree', alias, percent=percent, revision=revision).fields
            require(tree.get('children') == children and tree['focused'] == focused
                    and tree.get('editing', '0') == '0', 'Wrong controls or focus after reload')
        return tree, revision

    def pick(tree, key):
        hit = expect(client, 'pick', 'b', center(tree[key]))
        require(hit.fields['hit'] == key, 'Pick followed a position rather than the current keyed leaf')

    slider, number = ('demo/slider', 'slider'), ('demo/value', 'number')
    renamed, replaced = ('demo/value', 'slider'), ('demo/slider', 'number')
    row, _ = install(config(slider, number), 'demo/slider:slider,demo/value:number', '1')
    x, _, w, _ = coordinates(row['demo/slider'], 4)
    require(abs(coordinates(row['demo/value'], 4)[0] - x - w - 8) < 0.01, 'Wrong row gap')
    pick(row, 'demo/slider')
    pick(row, 'demo/value')
    expect(client, 'capture', code='denied')  # Even in the granted session.
    expect(client, 'act', 'b', 'demo/value right', code='action')

    text = config(number, slider, column=True)
    column, rev = install(text, 'demo/value:number,demo/slider:slider', '1')
    _, y, _, h = coordinates(column['demo/value'], 4)
    require(abs(coordinates(column['demo/slider'], 4)[1] - y - h - 12) < 0.01, 'Wrong column gap')
    expect(client, 'reload', arg=text, revision=rev)
    expect(client, 'reload', arg=config(slider, renamed), code='rejected', revision=rev)
    bad = config(renamed, replaced, layout={'demo/slider': {'width': 128}})
    expect(client, 'reload', arg=bad, code='rejected', revision=rev)
    kept = expect(client, 'tree', 'b', percent=25, revision=rev).fields
    require(kept['focused'] == '1' and kept['children'] == column['children'], 'Rejected reload changed controls')
    expect(client, 'act', 'b', 'demo/slider right', percent=75)
    expect(client, 'act', 'b', 'demo/slider left', percent=25)

    swapped, _ = install(config(renamed, replaced), 'demo/value:slider,demo/slider:number', '0')
    expect(client, 'capture', 'b', code='denied')
    pick(swapped, 'demo/value')
    expect(client, 'act', 'b', 'demo/slider left', code='action')
    expect(client, 'act', 'b', 'demo/value right', percent=75)
    expect(client, 'act', 'b', 'demo/value left', percent=25)
    single, single_rev = install(config(slider, layout={'demo/slider': {'width': 128}}), 'demo/slider:slider', '0')
    require(coordinates(single['demo/slider'], 4)[2] == 128, 'Single slider layout lost')
    sample = None
    if client.capture:
        shot = expect(client, 'capture', 'b', percent=25, revision=single_rev)
        require(shot.pixels and shot.fields['children'] == 'demo/slider:slider' and
                int(shot.fields['frame']) > int(single['frame']), 'Missing safe dynamic readback')
        sample = sample_slider(shot)
    else:
        expect(client, 'capture', 'b', code='denied')
    expect(client, 'act', arg='demo/slider left', percent=25)
    expect(client, 'act', arg='demo/slider right', percent=75)
    install(config(), '-', '0')
    expect(client, 'pick', arg=center(single['demo/slider']), code='miss')
    expect(client, 'act', arg='demo/slider left', code='action')
    install('{"schema":1,"scene":"progress"}', None, '0')
    expect(client, 'windows')
    return sample
