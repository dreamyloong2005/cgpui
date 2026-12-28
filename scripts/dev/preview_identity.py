"""Validate the fixed fields in every successful Progress windows receipt."""
import re


def window_identity(data, system, backend, capture, restore_prefix):
    keys = {'a', 'b', 'system', 'backend', 'software', 'adapter', 'capture'}
    schema = '1'
    if restore_prefix is not None:
        keys.add('schema')
        schema = data.get('schema')
        if schema not in ('1', '2') or restore_prefix != f'v{schema} ':
            raise ValueError('Wrong restored preview schema')
    if (data.keys() != keys or data['system'] != system or data['backend'] != backend
            or data['capture'] != str(int(capture)) or data['software'] not in ('0', '1')
            or not re.fullmatch('(?:[0-9a-f]{2}){1,512}', data['adapter'])):
        raise ValueError('Wrong preview system, device or permissions')
    return int(schema), (data['adapter'], data['software'])
