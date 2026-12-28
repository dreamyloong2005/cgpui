"""Allow only registered control keys and roles in CG1 Progress receipts."""

CONTROL_KEYS = frozenset(('demo/slider', 'demo/value'))


def control_fields(data, capture, action):
    if action and data.get('focused') != '1':
        raise ValueError('Action did not focus a slider')
    if 'demo/controls' not in data:
        return {'demo/slider'}
    if data.get('editing') not in ('0', '1') or 'children' not in data:
        raise ValueError('Missing control state')
    children = data['children']
    roles = {}
    for item in ([] if children == '-' else children.split(',')):
        key, _, role = item.partition(':')
        if (key not in CONTROL_KEYS or role not in ('slider', 'number')
                or key in roles or role in roles.values()):
            raise ValueError('Invalid Progress child')
        roles[key] = role
    slider, editor = data.get('focused') == '1', data['editing'] == '1'
    if (slider and (editor or 'slider' not in roles.values())
            or editor and 'number' not in roles.values()):
        raise ValueError('Invalid control focus')
    if capture and 'number' in roles.values():
        raise ValueError('Editable frame cannot be captured')
    return {'demo/controls', 'children', 'editing', *roles}
