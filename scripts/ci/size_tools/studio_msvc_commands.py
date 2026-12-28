"""Select mcpp compilations and fingerprint the parts common to MSVC size profiles."""
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import re

OBJECT = re.compile(r'obj/([a-zA-Z0-9_-]+)/[0-9a-f]{8}/((?:[a-zA-Z0-9_-]+/)*[a-zA-Z0-9_.-]+\.obj)')


def normalized(name):
    # The middle mcpp package instance can change with the compiler options.
    match = OBJECT.fullmatch(name) if isinstance(name, str) else None
    if not match:
        raise ValueError('Invalid MSVC object path')
    return f'obj/{match[1]}/{match[2]}'


def selected(edges):
    spellings = {}
    for edge in edges.values():
        if not edge.objects:
            raise ValueError('Empty MSVC link')
        seen = set()
        for name in edge.objects:
            key = normalized(name).casefold()
            if name in seen or spellings.setdefault(key, name) != name:
                raise ValueError('Duplicated or aliased MSVC object')
            seen.add(name)
    return spellings.values()  # Shared across programs; hash just once.


def _key(row, field):
    return os.path.normpath(os.path.join(row['directory'], row[field])).casefold()


def index(database):
    outputs, sources = {}, Counter()
    for row in database:
        if not isinstance(row, dict) or not all(isinstance(row.get(k), str) for k in ('output', 'file', 'directory')):
            raise ValueError('Invalid mcpp translation unit')
        args = row.get('arguments')
        if (not isinstance(args, list) or len(args) < 5 or not all(isinstance(a, str) for a in args)
                or args[-4:] != ['-c', row['file'], '-o', row['output']] or 'command' in row):
            raise ValueError('Ambiguous mcpp source or output')
        sources[_key(row, 'file')] += 1
        outputs.setdefault(_key(row, 'output'), []).append(row)
    return outputs, sources


def _relative(raw, root):
    path = Path(raw)
    if path.is_relative_to(root):
        return '$SOURCE/' + path.relative_to(root).as_posix()
    return raw  # Never hide changes in absolute SDK locations.


def signature(checked, root, target, switches):
    """Ignore only validated profile switches and local workspace/output names."""
    rows = []
    for name, _, args in checked:
        flags = []
        for arg in args[1:-4]:
            if arg in switches:
                continue
            if arg.startswith('-I'):
                arg = '-I' + _relative(arg[2:], root)
            elif arg == str(target / 'ifc.cache'):
                arg = '$TARGET/ifc.cache'
            flags.append(arg)
        rows.append([normalized(name), args[0], *flags, '-c', _relative(args[-3], root)])
    # Database and edge iteration order are incidental. Argument order within
    # each compile still matters; final link order is checked separately.
    return sha256(json.dumps(sorted(rows), separators=(',', ':')).encode()).hexdigest()
