"""Verify the native twin-window slider replay without accepting an editor capture."""


def check_slider(data, expected_code, require):
    recipe, group, steps = data['recipe'], data['group'], data['steps']
    expected_fill = 'FF0000' if expected_code else '66D9C4'
    require(recipe['scene'] == 'progress-retire-slider-v1' and recipe['expected_fill'] == expected_fill)
    require(data['tier'] == 'T2' and data['input'] == 'TestContext' and data['output'] == 'renderer-readback')
    require(group.keys() == {'a', 'b', 'device', 'b_image'})
    commands = [('windows', None), ('tree', 'a'), ('tree', 'b'), ('act', 'b'), ('act', 'a'),
                ('reload', 'a'), ('tree', 'b'), ('reload', 'a'), ('capture', 'b')]
    if not expected_code:
        commands.append(('windows', None))
    require([(s['verb'], s['window']) for s in steps] == commands)
    require([s['id'] for s in steps if 'comparison' in s] == [9])
    require([s['id'] for s in steps if 'event' in s] == [4, 5])

    frames = {}
    revision = 0
    fields = {'frame', 'revision', 'percent', 'focused', 'viewport', 'dpi', 'root', 'bar', 'slider'}
    for index, step in enumerate(steps, 1):
        verb, alias = step['verb'], step['window']
        require(step['id'] == index and step['status'] == 'ok')
        if verb in ('windows', 'reload'):
            new = step['frames']
            require(new.keys() == {'a', 'b'} and 'tree' not in step)
            for w in 'ab':
                require(type(new[w]) is int and new[w] >= frames.get(w, 0) + int(verb == 'reload'))
            frames = new.copy()
            if verb == 'reload':
                revision = step['revision']
                require(revision == index)
            continue

        tree = step['tree']
        require(tree['revision'] == revision and tree['root'] == 0 and tree['bar'] == [150, 96, 100, 20])
        require(tree['viewport'] == [400, 240] and group[alias] == dict(viewport=tree['viewport'], dpi=tree['dpi']))
        require(type(tree['frame']) is int and tree['frame'] >= frames[alias] + int(verb != 'tree'))
        frames[alias] = tree['frame']
        require(tree['percent'] == (75 if index in (3, 5) else 25) and tree['focused'] is (verb == 'act'))
        if verb == 'act':
            event = step['event']
            require(step['key'] == 'demo/slider' and step['direction'] == ('left' if index == 4 else 'right'))
            require(type(event['sequence']) is int and event['sequence'] > 0 and event['kind'] == 'keyboard_key')
            require(event['target'] == 'demo/slider' and event['consumed'] is True and event['cancelled'] is False)
        if not revision:
            require(tree.keys() == fields and tree['slider'] == [100, 148, 200, 24])
            continue

        controls = fields | {'controls', 'children', 'editing'}
        require(tree['editing'] is False)
        if index == 7:
            require(tree.keys() == controls | {'number_bounds'})
            require(tree['children'] == 'demo/value:slider,demo/slider:number')
            require(tree['controls'] == [64, 148, 272, 24] and tree['slider'] == [64, 148, 200, 24])
            require(tree['number_bounds'] == [272, 148, 64, 24])
        else:
            require(tree.keys() == controls and tree['children'] == 'demo/slider:slider')
            require(tree['controls'] == tree['slider'] == [136, 148, 128, 24])
            sample = step['comparison']
            require(sample['fill'] == expected_fill and sample['encoding'] == group['b_image']['encoding'])
            require(sample['encoding'] in ('linear', 'srgb') and 0 <= sample['mismatched'] <= sample['checked'])
