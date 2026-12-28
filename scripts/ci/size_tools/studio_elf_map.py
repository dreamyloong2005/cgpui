"""Audit GNU ld's output .text ranges, not addresses of exported symbols."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
import re

from .studio_elf_objects import owner


MARKER = 'Linker script and memory map'
OUTPUT = re.compile(r'OUTPUT\(.+ elf64-x86-64\)')
HEX = r'0x[0-9a-f]+'
HEADER = re.compile(rf'\.text\s+({HEX})\s+({HEX})')
SECTION = re.compile(r'\.(?:text(?:\.\S+)?|gnu\.linkonce\.t\.\S+)')


def _body(lines):
    """Exclude discarded sections and require an unambiguous, complete map."""
    started = found = active = ended = False
    for line in lines:
        line = line.rstrip()
        if not line:
            continue
        if ended:
            raise ValueError('Unexpected data after GNU ld map footer')
        if line == MARKER:
            if started:
                raise ValueError('Duplicate GNU ld map')
            started = True
        if not started:
            continue
        if line[0].isspace():
            if active:
                yield line.strip()
            continue
        active = False
        if line.split(maxsplit=1)[0] == '.text':
            if found or not HEADER.fullmatch(line):
                raise ValueError('Duplicate or malformed output .text')
            found = active = True
            yield line
        if OUTPUT.fullmatch(line):
            ended = True
    if not found or not ended:
        raise ValueError('Incomplete GNU ld map')


def _ranges(lines):
    for row in lines:
        if row.startswith('*(') and row.endswith(')'):
            continue
        fields = row.split()
        if re.fullmatch(HEX, fields[0]):
            # A symbol or alias has an address, but no input-section size.
            if len(fields) < 2 or re.fullmatch(HEX, fields[1]):
                raise ValueError('Orphaned .text continuation')
            continue
        label, *parts = fields
        fill = label == '*fill*'
        if not fill:
            if not SECTION.fullmatch(label):
                raise ValueError('Unsupported .text input section')
            # Long section names wrap: consume the next address/size/object row.
            if not parts:
                parts = next(lines, '').split()
        if len(parts) != (2 if fill else 3) or not all(re.fullmatch(HEX, x) for x in parts[:2]):
            raise ValueError('Malformed GNU ld .text range')
        yield int(parts[0], 16), int(parts[1], 16), None if fill else parts[2]


def _top(counts):
    names = sorted(counts, key=lambda name: (-counts[name], name))
    return [dict(name=name, bytes=counts[name]) for name in names[:20]]


def read(path, expected):
    data = path.read_bytes()
    lines = _body(data.decode('utf8').splitlines())
    header = next(lines)
    _, address, size = header.split()
    start = cursor = int(address, 16)
    if type(expected) is not int or expected <= 0 or int(size, 16) != expected:
        raise ValueError('GNU ld map disagrees with ELF .text size')
    objects, libraries = Counter(), Counter()
    filler = 0
    for offset, length, source in _ranges(lines):
        if offset != cursor or length > start + expected - cursor:
            raise ValueError('Overlapping, missing or out-of-bounds GNU ld .text range')
        cursor += length
        if source is None:
            filler += length
        else:
            library, key = owner(source)
            if length:
                objects[key] += length
                libraries[library] += length
    if cursor != start + expected or not objects:
        raise ValueError('Incomplete GNU ld .text accounting')
    records = ''.join(f'{key}\t{objects[key]}\n' for key in sorted(objects))
    summary = dict(attribution_sha256=sha256(records.encode()).hexdigest(),
                   map_sha256=sha256(data).hexdigest(), text_bytes=expected, attributed_bytes=objects.total(),
                   unattributed_bytes=expected - objects.total(), fill_bytes=filler,
                   objects=len(objects), libraries=len(libraries), top_objects=_top(objects),
                   top_libraries=_top(libraries))
    return summary, objects, libraries


def _changes(before, after):
    """Rank positive savings only; calculate deltas on all inputs before truncation."""
    changes = before - after
    return [dict(name=row['name'], before_bytes=before[row['name']], after_bytes=after[row['name']],
                 saved_bytes=row['bytes']) for row in _top(changes)]


def compare(before: Path, after: Path, before_text_bytes: int, after_text_bytes: int) -> dict:
    """mcpp package, archive and input-object rankings are views of the same bytes."""
    a, a_obj, a_lib = read(before, before_text_bytes)
    b, b_obj, b_lib = read(after, after_text_bytes)
    return dict(before=a, after=b, text_saved_bytes=before_text_bytes - after_text_bytes,
                object_savings=_changes(a_obj, b_obj), library_savings=_changes(a_lib, b_lib))
