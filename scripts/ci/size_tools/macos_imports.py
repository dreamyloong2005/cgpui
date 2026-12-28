"""Read direct dependencies and undefined symbols from thin macOS mcpp outputs."""
from struct import unpack_from

from metal_shader_payloads import require_macos_executable

SEGMENT64, SYMTAB, DYSYMTAB = 0x19, 2, 0xB
# LC_LOAD_DYLIB, WEAK, REEXPORT, LAZY and UPWARD all occupy library ordinals.
LOADS = {0xC, 0x80000018, 0x8000001F, 0x20, 0x80000023}


def string_at(data, start, end):
    if not 0 <= start < end <= len(data):
        raise ValueError('String offset outside table')
    stop = data.find(b'\0', start, end)
    if stop <= start:
        raise ValueError('Empty or unterminated Mach-O string')
    return data[start:stop].decode('utf-8')


def dependencies(path, data):
    """No execution, byte searching or inference from C++ source paths."""
    require_macos_executable(path, data)
    count, size, flags = unpack_from('<III', data, 16)
    if not flags & 0x80 or flags & 0x100:  # MH_TWOLEVEL, MH_FORCE_FLAT
        raise ValueError('Expected the Mach-O two-level namespace')
    commands, libraries = {}, []
    offset = 32
    for _ in range(count):
        kind, length = unpack_from('<II', data, offset)
        if kind in LOADS:
            if length < 32:
                raise ValueError('Short dylib command')
            name, = unpack_from('<I', data, offset + 8)
            if name < 24:
                raise ValueError('Dylib name overlaps header')
            libraries.append(string_at(data, offset + name, offset + length))
        elif kind == SEGMENT64:
            if length < 72 or length != 72 + 80 * unpack_from('<I', data, offset + 64)[0]:
                raise ValueError('Bad 64-bit segment size')
            if data[offset + 8:offset + 24] == b'__LINKEDIT'.ljust(16, b'\0'):
                if kind in commands:
                    raise ValueError('Duplicate __LINKEDIT')
                commands[kind] = unpack_from('<QQ', data, offset + 40)
        elif kind in (SYMTAB, DYSYMTAB):
            if kind in commands or length != (24 if kind == SYMTAB else 80):
                raise ValueError('Duplicate or malformed symbol table command')
            commands[kind] = unpack_from('<4I' if kind == SYMTAB else '<6I', data, offset + 8)
        offset += length
    if len(commands) != 3 or not libraries or len(set(libraries)) != len(libraries):
        raise ValueError(f'{path}: expected symbol tables and distinct dependencies')
    link, length = commands[SEGMENT64]
    symbols, total, strings, nbytes = commands[SYMTAB]
    local, nlocal, defined, ndefined, first, number = commands[DYSYMTAB]
    if not (32 + size <= link <= symbols < symbols + total * 16 <= strings < strings + nbytes
            <= link + length <= len(data)):
        raise ValueError('Symbol or string table outside __LINKEDIT')
    if local or defined != nlocal or first != defined + ndefined or not number or first + number != total:
        raise ValueError('Inconsistent Mach-O symbol ranges')
    imports = {}
    for index in range(total):
        name, kind, section, desc, value = unpack_from('<IBBHQ', data, symbols + 16 * index)
        if index < first:
            if kind == 1:
                raise ValueError('Undefined symbol outside import range')
            continue
        ordinal = desc >> 8
        if kind != 1 or section or value or not 1 <= ordinal <= min(len(libraries), 0xFD) or not name:
            raise ValueError('Expected a two-level external undefined symbol')
        symbol = string_at(data, strings + name, strings + nbytes)
        if symbol in imports:
            raise ValueError('Duplicate import')
        imports[symbol] = libraries[ordinal - 1]
    return libraries, imports
