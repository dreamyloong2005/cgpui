"""Check x64 COFF C13 streams. Presence of line records is not PDB resolution."""
from hashlib import sha256
from pathlib import Path
from struct import unpack_from

from .studio_msvc_commands import normalized
from .studio_msvc_files import regular
from .studio_msvc_objects import _header


def _records(body, *, types):
    at = 0
    while at < len(body):
        if at + 4 > len(body):
            raise ValueError('Truncated CodeView record')
        size, leaf = unpack_from('<HH', body, at)
        at += size + 2  # Excludes the length field. Only LF records require alignment.
        if not leaf or size < 2 or (types and at % 4) or at > len(body):
            raise ValueError('Invalid CodeView record bounds')
        if types and leaf in (0x0016, 0x1501, 0x1515):  # LF_TYPESERVER_ST, LF_TYPESERVER, LF_TYPESERVER2
            raise ValueError('External CodeView type server instead of embedded /Z7 records')


def _lines(body):
    if len(body) < 24:
        raise ValueError('Missing CodeView line header or blocks')
    flags, = unpack_from('<H', body, 6)
    at = 12
    while at < len(body):
        if at + 12 > len(body):
            raise ValueError('Truncated CodeView line block')
        count, size = unpack_from('<II', body, at + 4)
        # The block size includes its header, line entries and optional columns.
        if not count or flags > 1 or size != 12 + count * (8 + 4 * flags) or at + size > len(body):
            raise ValueError('Invalid CodeView line block bounds')
        at += size


def _symbols(body):
    at = count = 0
    found = False
    while at < len(body):
        if at + 8 > len(body):
            raise ValueError('Truncated CodeView subsection')
        kind, size = unpack_from('<II', body, at)
        start = at + 8
        at = (start + size + 3) & ~3
        if at > len(body):
            raise ValueError('Invalid CodeView subsection bounds')
        if kind == 0xf1 and size:  # DEBUG_S_SYMBOLS
            _records(body[start:start + size], types=False)
            found = True
        elif kind == 0xf2:  # DEBUG_S_LINES
            _lines(body[start:start + size])
            count += 1
    return count, found


def _streams(raw):
    end, symbols = _header(raw, 0x8664)
    starts = []
    lines = tables = types = 0
    has_symbols = False
    for at in range(20, end, 40):
        name, size, start = unpack_from('<8s8xII', raw, at)
        if name not in (b'.debug$T', b'.debug$S'):
            continue
        if start < end or size <= 4 or start + size > symbols or unpack_from('<I', raw, start)[0] != 4:
            raise ValueError('Missing C13 signature or invalid debug section bounds')
        starts.append((start, start + size))
        body = memoryview(raw)[start + 4:start + size]
        if name == b'.debug$T':
            _records(body, types=True)
            types += 1
        else:
            count, found = _symbols(body)
            has_symbols |= found
            lines += count
            tables += 1
    starts.sort()
    if not has_symbols or types != 1 or any(a[1] > b[0] for a, b in zip(starts, starts[1:])):
        raise ValueError('Missing or overlapping CodeView sections')
    return lines, tables


def check_objects(directory: Path, records: dict) -> dict:
    """Re-read the selected, verified inspect_inputs records; count each object once."""
    if not directory.is_absolute() or not isinstance(records, dict) or not records:
        raise ValueError('Expected a nonempty CodeView object inventory')
    seen = set()
    lines = tables = covered = 0
    for name, fact in records.items():
        key = normalized(name).casefold()
        if (key in seen or not isinstance(fact, dict) or fact.get('language') not in ('c', 'c++')
                or type(fact.get('bytes')) is not int or fact['bytes'] <= 0):
            raise ValueError('Invalid or duplicate CodeView object')
        seen.add(key)
        try:
            path = regular(directory / name)
            if path.stat().st_size != fact['bytes']:
                raise ValueError(f'Resized CodeView object: {name}')
            raw = path.read_bytes()
            if len(raw) != fact['bytes'] or sha256(raw).hexdigest() != fact.get('sha256'):
                raise ValueError('Changed CodeView data')
            count, sections = _streams(raw)
        except (ValueError, OSError, RuntimeError) as exc:
            raise ValueError(f'Invalid CodeView object: {name}: {exc}') from exc
        lines += count
        covered += bool(count)
        tables += sections
    return dict(objects=len(seen), objects_with_lines=covered, line_subsections=lines,
                symbol_sections=tables, type_sections=len(seen))
