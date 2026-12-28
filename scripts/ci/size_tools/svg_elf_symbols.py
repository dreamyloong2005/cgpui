"""Separate and verify debug evidence on staged ELF programs only."""
from hashlib import sha256
import os
from pathlib import Path
import re
from struct import pack, unpack_from
import subprocess
from tempfile import TemporaryDirectory
from zlib import crc32

ENTRIES = {'lab_svg_window': 'vector.cpp', 'lab_bitmap_window': 'bitmap.cpp'}
PROGRAMS = ENTRIES | {'lab_studio': 'main.cpp', 'lab_studio_probe': 'native.cpp'}


def section_table(data):
    """ELF64 little endian, ordinary section indices. NOBITS has no file bytes."""
    if len(data) < 64 or data[:7] != b'\x7fELF\x02\x01\x01':
        raise ValueError('Expected ELF64 little endian')
    start, = unpack_from('<Q', data, 40)
    size, count, names = unpack_from('<HHH', data, 58)
    if size != 64 or start < 64 or not 0 < names < count or start + count * size > len(data):
        raise ValueError('Invalid ELF section table')

    def section(index):
        entry = start + index * size
        name, kind = unpack_from('<II', data, entry)
        offset, length = unpack_from('<QQ', data, entry + 24)
        if kind not in (0, 8) and offset + length > len(data):
            raise ValueError('Invalid ELF file-backed section')
        return name, kind, offset, length

    _, kind, offset, length = section(names)
    strings = data[offset:offset + length]
    if kind != 3 or not strings.endswith(b'\0'):
        raise ValueError('Invalid ELF name table')
    for i in range(1, count):
        index, kind, offset, length = section(i)
        if index >= len(strings):
            raise ValueError('Invalid ELF section name')
        name = strings[index:strings.index(b'\0', index)]
        yield name, kind, offset, length


def sections(data):
    result = {}
    for name, kind, offset, length in section_table(data):
        if name in (b'.text', b'.debug_line', b'.symtab', b'.gnu_debuglink', b'.note.gnu.build-id'):
            if name in result:
                raise ValueError('Duplicate ELF evidence section')
            result[name] = b'' if kind in (0, 8) else data[offset:offset + length]
    return result


def build_id(parts):
    note = parts.get(b'.note.gnu.build-id', b'')
    if len(note) < 17:
        raise ValueError('Missing GNU build ID')
    names, length, kind = unpack_from('<III', note)
    if (names != 4 or kind != 3 or note[12:16] != b'GNU\0' or not length
            or len(note) != 16 + (length + 3) // 4 * 4):
        raise ValueError('Invalid GNU build ID')
    return note[16:16 + length].hex()


def verify_pair(stripped, debug, filename, *, original=None):
    after, symbols = map(sections, (stripped, debug))
    identity = build_id(after)
    before = sections(original) if original is not None else None
    if build_id(symbols) != identity or (before is not None and build_id(before) != identity):
        raise ValueError('Mismatched GNU build ID')
    if before is not None and after.get(b'.text') != before.get(b'.text'):
        raise ValueError('Changed executable code')
    if not after.get(b'.text'):
        raise ValueError('Missing executable code')
    for key in (b'.symtab', b'.debug_line'):
        if key in after or not symbols.get(key):
            raise ValueError('Expected separate symbols and line information')
    name = filename.encode('ascii') + b'\0'
    checksum = crc32(debug)
    if after.get(b'.gnu_debuglink') != name + bytes(-len(name) % 4) + pack('<I', checksum):
        raise ValueError('Mismatched GNU debuglink filename or CRC32')
    return identity, checksum


def verify(original, stripped, debug, filename):
    return verify_pair(stripped, debug, filename, original=original)


def tool(*args):
    return subprocess.check_output(args, timeout=60, env=dict(os.environ, LC_ALL='C', DEBUGINFOD_URLS=''))


def source_line(executable, symbols):
    hits = re.findall(rb'^([0-9a-fA-F]+) T main$', tool('nm', '--defined-only', executable), re.M)
    if len(hits) != 1:
        raise ValueError('Expected a unique ELF main')
    address = '0x' + hits[0].decode('ascii')
    line = tool('addr2line', '-e', symbols, address).strip()
    location = re.fullmatch(rb'(?:.*/)?([^/]+):([1-9]\d*)(?: \(discriminator \d+\))?', line)
    if not location or location[1] != PROGRAMS[executable.name].encode('ascii'):
        raise ValueError('Could not restore the expected program source line')
    return address, PROGRAMS[executable.name], int(location[2])


def split(executable: Path, symbol_dir: Path) -> dict:
    """Replace only a staged program after all independent symbol checks pass."""
    if (executable.name not in PROGRAMS or executable.resolve(strict=True) != executable
            or not executable.is_file() or not symbol_dir.is_dir() or symbol_dir == executable.parent
            or symbol_dir.resolve(strict=True) != symbol_dir or executable.stat().st_nlink != 1
            or any((p / 'build.ninja').is_file() for p in executable.parents)):
        raise ValueError('Expected an absolute staged executable and a separate symbols directory')
    debug_file = symbol_dir / (executable.name + '.debug')
    if os.path.lexists(debug_file):
        raise FileExistsError(debug_file)
    original = executable.read_bytes()
    with TemporaryDirectory(dir=executable.parent) as tmp:
        symbols = Path(tmp) / debug_file.name
        stripped, linked = Path(tmp) / 'stripped', Path(tmp) / 'linked'
        tool('objcopy', '--only-keep-debug', executable, symbols)
        tool('strip', '--strip-unneeded', '-o', stripped, executable)
        tool('objcopy', f'--add-gnu-debuglink={symbols}', stripped, linked)
        clean, debug = linked.read_bytes(), symbols.read_bytes()
        identity, checksum = verify(original, clean, debug, debug_file.name)
        address, source, line = source_line(executable, symbols)
        if original != executable.read_bytes() or not os.access(linked, os.X_OK):
            raise ValueError('Staging changed or the stripped binary is not executable')
        with debug_file.open('xb') as stream:
            stream.write(debug)
        linked.replace(executable)
    return dict(exe_bytes=len(clean), exe_sha256=sha256(clean).hexdigest(), build_id=identity,
                debug_file=debug_file.name, debug_bytes=len(debug), debug_sha256=sha256(debug).hexdigest(),
                debuglink_crc32=checksum, main_address=address, source=source, line=line)
