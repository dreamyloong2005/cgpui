"""Strict file checks shared by R0 and P6. No desktop access or process launch."""
import json

if __package__:
    from .chart_pairs import byte_identity, identity
else:
    from chart_pairs import byte_identity, identity


def _unique(pairs):
    data = dict(pairs)
    if len(data) != len(pairs):
        raise ValueError('Duplicate field in benchmark evidence')
    return data


def _invalid(value):
    raise ValueError(f'Invalid JSON number: {value}')


def read(path):
    return parse(path.read_bytes())


def parse(data):
    return json.loads(data, object_pairs_hook=_unique, parse_constant=_invalid)


def release_commands(database, folder, units):
    """Check selected translation units; not a substitute for auditing the link graph."""
    return release_rows(read(database), folder, units)


def release_rows(rows, folder, units):
    if not isinstance(rows, list) or not all(isinstance(r, dict) for r in rows):
        raise ValueError('Expected compile_commands array')
    result = {}
    for name in units:
        suffix = f'/{folder}/{name}'
        match = [r for r in rows if ('/' + str(r.get('file', '')).replace('\\', '/')).endswith(suffix)]
        args = match[0].get('arguments') if len(match) == 1 else None
        if (not isinstance(args, list) or not all(isinstance(a, str) for a in args)
                or not all(flag in args for flag in ('/O2', '/MT', '/DNDEBUG'))
                or any(a[1:] in ('Od', 'O1', 'MD', 'MDd', 'MTd', 'UNDEBUG', 'D_DEBUG')
                       for a in args if a.startswith(('/', '-')))):
            raise ValueError(f'Expected a unique MSVC Release command for {name}')
        result[name] = match[0]
    return result


def same(expected, actual, label):
    # In particular, Python equality would accept a boolean false as exit 0.
    def normalized(data):
        return json.dumps(data, allow_nan=False, sort_keys=True)
    if normalized(expected) != normalized(actual):
        raise ValueError(f'Inconsistent {label}')


def completed_log(root, index, mode, desktop):
    # Derive the filename from the checked launch order, not from a receipt.
    stem = f'{index:02}-{mode}'
    path = root / (stem + '.log')
    data = path.read_bytes()
    receipt = dict(mode=mode, exit=0, host=desktop, raw=byte_identity(path, data))
    same(receipt, read(root / (stem + '.json')), stem)
    return receipt, data  # Parse the very bytes whose digest was checked.


def check_saved(root, inputs, receipts):
    same(inputs, read(root / 'inputs.json'), 'inputs')
    for index, (mode, receipt) in enumerate(zip(inputs['order'], receipts, strict=True)):
        path = root / f'{index:02}-{mode}.log'
        same(receipt, read(path.with_suffix('.json')), path.stem)
        same(receipt['raw'], identity(path), path.name)
