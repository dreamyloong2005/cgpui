"""Match the buffer ABI of Slang's S1/S3/S4 Metal wrappers, not argument order."""
import re


def reflected_buffers(params, names):
    if [p['name'] for p in params] != list(names):
        raise ValueError('Unexpected Metal resource bindings')
    for index, param in enumerate(params):
        # Slang reflects a Metal buffer and its descriptor table slot together.
        expected = [dict(kind='constantBuffer', index=index), dict(kind='descriptorTableSlot', index=index)]
        if param.get('bindings') != expected:
            raise ValueError(f'Unexpected Metal binding for {param["name"]}')


def reflected_unused(entry, name):
    rows = [b for b in entry.get('bindings', []) if b['name'] == name]
    if len(rows) != 1:
        return False
    bindings = rows[0].get('bindings', [])
    return bool(bindings) and all(b.get('used') == 0 for b in bindings)


def source_buffers(text, names, *, optional=None):
    # Slang may put buffer(2) before buffer(0) in the function signature.
    # Stripping the generated name suffix is safe for these fixed wrapper
    # identifiers. Sorting the indices alone would accept switched roles.
    expected = {(name, str(index)) for index, name in enumerate(names)}
    fields = re.findall(r'\b([A-Za-z_]\w*)\s+\[\[buffer\((\d+)\)\]\]', text)
    actual = {(re.sub(r'_\d+$', '', name), index) for name, index in fields}
    required = {pair for pair in expected if pair[0] != optional}
    if (not required <= actual <= expected or len(actual) != len(fields)
            or len(fields) != len(re.findall(r'\[\[\s*buffer\b', text))
            or re.search(r'\[\[\s*(texture|sampler)\b', text)):
        raise ValueError('Unexpected Metal source bindings')
