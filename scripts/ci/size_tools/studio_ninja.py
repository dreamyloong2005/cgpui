"""Read only mcpp's Windows MSVC cxx_link format. Never execute Ninja commands."""
import re


def check_toolchain(graph, linker):
    """Bind mcpp's three global tools to bare paths in the selected MSVC toolset."""
    if linker is None or not linker.is_absolute() or linker.name.lower() != 'link.exe':
        raise ValueError('Expected an absolute MSVC linker path')
    compiler = linker.with_name('cl.exe')
    pending = {'cc': compiler, 'cxx': compiler, 'ld': linker}
    for line in graph.splitlines():
        match = re.fullmatch(r'\s*(cc|cxx|ld)\s*=\s*(.*)', line)
        if not match:
            continue
        path = pending.pop(match[1], None)
        if not path or line[0].isspace():
            raise ValueError('Duplicate or local MSVC tool definition')
        raw = path.as_posix()
        if match[2] != f'"{raw}"' and (' ' in raw or match[2] != raw):
            raise ValueError(f'Unexpected MSVC tool or embedded option: {match[1]}')
    if pending:
        raise ValueError('Missing MSVC tool definition')


def bindings(lines, start):
    values = {}
    for i in range(start, len(lines)):
        if not lines[i].startswith(' '):
            break
        key, sep, value = lines[i].strip().partition('=')
        key = key.strip()
        if not sep or key in values:
            raise ValueError(f'Invalid Ninja binding on line {i + 1}')
        values[key] = value.strip()
    return values


def link_edges(graph, targets, *, profile='release'):
    """Check the effective MSVC linker mode per output; return only objects and libraries."""
    if profile not in ('release', 'ship-size', 'ship-gw', 'ship-lto', 'ship-lines'):
        raise ValueError('Unsupported MSVC linker profile')
    required = ['/LTCG'] if profile == 'ship-lto' else []
    lines = graph.splitlines()
    defaults, found = {}, {}
    valid_rule = False
    for index, line in enumerate(lines):
        if line.startswith(('include ', 'subninja ')):
            raise ValueError('Expected a self-contained mcpp graph')
        if line == 'rule cxx_link':
            rule = bindings(lines, index + 1)
            command = rule.get('command', '').split()
            if (valid_rule or command[-6:] != ['$ld', '/nologo', '/OUT:$out', '@$out.rsp',
                                               '$ldflags', '$unit_ldflags']
                    or rule.get('rspfile') != '$out.rsp'
                    or rule.get('rspfile_content', '').lstrip('\ufeff') != '$in_newline'):
                raise ValueError('Unsupported MSVC cxx_link rule')
            valid_rule = True
        if line.startswith(('ldflags', 'unit_ldflags')):
            match = re.fullmatch(r'((?:unit_)?ldflags)\s*=\s*(.*)', line)
            if not match or match[1] in defaults or found:
                raise ValueError('Unsupported global linker flags')
            defaults[match[1]] = match[2]
        if not line.startswith('build bin/'):
            continue
        words = line.split()
        name = targets.get(words[1].rstrip(':'))
        if not name:
            continue
        if not valid_rule or name in found or words[2:4] != [':', 'cxx_link']:
            raise ValueError(f'Duplicate or unsupported link edge for {name}')
        local = bindings(lines, index + 1)
        if local.keys() - {'ldflags', 'unit_ldflags', 'c_ldflags'}:
            raise ValueError(f'Unexpected link bindings for {name}')
        # mcpp omits an edge override when it matches the global default.
        # The cxx_link rule consumes both sets of flags, never c_ldflags.
        # A global /LTCG can be shadowed locally or duplicated in unit_ldflags.
        flags = defaults | local
        options, libraries = [], []
        for arg in flags.get('ldflags', '').split() + flags.get('unit_ldflags', '').split():
            if re.fullmatch(r'[\w.-]+\.lib', arg, re.ASCII | re.I):
                libraries.append(arg)
            else:
                options.append(arg)
        if 'ldflags' not in flags or options != required:
            raise ValueError(f'Unexpected MSVC linker options for {name} ({profile})')
        # Dependencies after || stage runtime files; these are not linker inputs.
        inputs = words[4:words.index('||') if '||' in words else None]
        # Keep order and repetitions for the optional diagnostic map relink.
        found[name] = inputs, libraries
    missing = set(targets.values()) - found.keys()
    if missing:
        raise ValueError(f'Missing link edges: {sorted(missing)}')
    return found
