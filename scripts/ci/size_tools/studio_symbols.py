"""Count MSVC x64 /MAP function records. An address is not a function size."""
from collections import Counter, defaultdict
import re

PUBLICS = b'Address Publics by Value Rva+Base Lib:Object'.split()
CIL = b'* CIL library *:* CIL module *'


def functions(data, *, check_symbol=None, ltcg=False, text=None):
    # Parse bytes: non-ASCII symbol names can use the linker's local code page.
    section = 0
    for line in data.splitlines():
        fields = line.split()
        if fields == PUBLICS:
            if section:
                raise ValueError('Duplicate MAP publics table')
            section = 1
        elif fields == [b'Static', b'symbols']:
            if section != 1:
                raise ValueError('Missing or out-of-order MAP tables')
            section = 2
        elif section and fields and fields[:3] != [b'entry', b'point', b'at']:
            # MSVC 19.44 emits the same synthetic owner on LTCG functions
            # (f i) and data (no flags). Data still goes through check_symbol
            # but must not create a function anchor or enter .text accounting.
            if ltcg and fields[3:] == CIL.split():
                fields = fields[:3] + [CIL]
            elif ltcg and fields[3:5] == [b'f', b'i'] and fields[5:] == CIL.split():
                fields = fields[:5] + [CIL]
            if (len(fields) < 4 or not re.fullmatch(rb'[\da-f]{4}:[\da-f]{8}', fields[0], re.I)
                    or not re.fullmatch(rb'[\da-f]{16}', fields[2], re.I)
                    or fields[3:-1] not in ([], [b'i'], [b'f'], [b'f', b'i'])):
                raise ValueError('Unsupported MSVC x64 MAP symbol row')
            owner = fields[-1].lower()
            if check_symbol is not None:
                check_symbol(fields[1], owner)  # Includes retained data and static symbols.
            if len(fields) > 4 and fields[3] == b'f':
                address = int(fields[2], 16)
                if text is not None:
                    segment, offset = (int(part, 16) for part in fields[0].split(b':'))
                    if (segment != text['text_section'] or offset >= text['virtual_bytes']
                            or address != text['image_base'] + text['text_rva'] + offset):
                        raise ValueError('Function outside or inconsistent with PE .text')
                yield address, owner, fields[1].startswith(b'??__E')
    if section != 2:
        raise ValueError('Missing MAP tables')


def direct_objects(objects):
    # A Lib:Object entry such as libc:window.obj must never match a direct
    # window.obj. Multiple direct inputs can also share a basename.
    sources = defaultdict(list)
    for path in objects:
        match = re.fullmatch(r'obj/([\w-]+)/(?:[\w-]+/)*([\w.-]+\.obj)', path, re.ASCII | re.I)
        if not match:
            raise ValueError('Unsupported direct object path')
        sources[match[2].lower().encode('ascii')].append((match[1], match[2]))
    return sources


def summarize(data: bytes, objects: list[str], *, check_symbol=None, ltcg=False) -> dict:
    sources = direct_objects(objects)
    examples = {f'{owner}/{leaf}': 0 for matches in sources.values() if len(matches) == 1
                for owner, leaf in matches if owner.startswith(('cgpui_component-lab', 'cgpui_example-'))}
    addresses, owners, ambiguous = Counter(), Counter(), Counter()
    initializers, ambiguous_initializers = Counter(), Counter()
    other = cil = 0
    for address, name, initializer in functions(data, check_symbol=check_symbol, ltcg=ltcg):
        addresses[address] += 1
        if name == CIL.lower():
            cil += 1
            continue
        matches = sources.get(name)
        if not matches:
            other += 1
        elif len(matches) > 1:
            leaf = name.decode('ascii')
            ambiguous[leaf] += 1
            if initializer:
                ambiguous_initializers[leaf] += 1
        else:
            owner, leaf = matches[0]
            owners[owner] += 1
            key = f'{owner}/{leaf}'
            if key in examples:
                examples[key] += 1
            if initializer:
                initializers[key] += 1
    if not addresses:
        raise ValueError('No MAP function records')
    return dict(function_rows=sum(addresses.values()), distinct_function_addresses=len(addresses),
                shared_function_addresses=sum(n > 1 for n in addresses.values()),
                function_rows_by_owner=dict(owners), ambiguous_object_rows=dict(ambiguous),
                other_function_rows=other, dynamic_initializer_rows=dict(initializers),
                ambiguous_initializer_rows=dict(ambiguous_initializers), example_object_rows=examples,
                **({'cil_function_rows': cil} if ltcg else {}))
