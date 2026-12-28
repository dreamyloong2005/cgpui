"""Check the observed x64 MSVC object containers, not IR semantics or emitted machine code."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
from struct import unpack_from
from uuid import UUID

from .studio_msvc_commands import normalized
from .studio_msvc_inputs import PROFILES

# ANON_OBJECT_HEADER v1 observed in MSVC 19.44 /GL output. The initial
# 00 00 ff ff alone also matches import headers and extended COFF (bigobj).
LTCG_ID = UUID('0cb3fe38-d9a5-4dab-ac9b-d6b6222653c2').bytes_le


def _header(data, expected):
    """Require a complete COFF envelope, not a full section or symbol parser."""
    if len(data) < 20:
        raise ValueError('Truncated COFF header')
    machine, count, _, symbols, entries, optional, flags = unpack_from('<HHIIIHH', data)
    end = 20 + count * 40
    strings = symbols + entries * 18
    if (machine != expected or optional or flags or not count or end > symbols
            or not entries or strings + 4 > len(data)):
        raise ValueError('Unsupported MSVC COFF container')
    size, = unpack_from('<I', data, strings)
    if size < 4 or strings + size != len(data):
        raise ValueError('Invalid MSVC COFF string table bounds')
    return end, symbols


def object_kind(raw):
    if not raw.startswith(b'\x00\x00\xff\xff'):
        _header(raw, 0x8664)
        return 'coff'
    if len(raw) < 32:
        raise ValueError('Truncated anonymous object')
    version, machine, _, guid, size = unpack_from('<HHI16sI', raw, 4)
    if version != 1 or machine != 0x8664 or guid != LTCG_ID or size != len(raw) - 32:
        raise ValueError('Not an MSVC x64 LTCG anonymous object')
    body = memoryview(raw)[32:]
    end, symbols = _header(body, 0x0c13)
    found = False
    for at in range(20, end, 40):
        name, length, start = unpack_from('<8s8xII', body, at)
        if name.startswith(b'.cil$') and length:
            if start < end or start + length > symbols:
                raise ValueError('Invalid MSVC LTCG section bounds')
            found = True
    if not found:
        raise ValueError('Missing MSVC LTCG payload')
    return 'ltcg'


def object_kinds(target: Path, records: dict, *, profile: str) -> dict:
    """Recheck every selected file against inspect_inputs before counting observed kinds."""
    if (not isinstance(profile, str) or profile not in PROFILES or not isinstance(records, dict)
            or not records or not target.is_absolute()):
        raise ValueError('Expected selected MSVC objects and a known profile')
    expected = 'ltcg' if profile == 'ship-lto' else 'coff'
    seen, counts = set(), Counter()
    for name, metadata in records.items():
        identity = normalized(name).casefold()
        if (identity in seen or not isinstance(metadata, dict) or metadata.get('language') not in ('c', 'c++')
                or type(metadata.get('bytes')) is not int or metadata['bytes'] <= 0):
            raise ValueError('Invalid or duplicated MSVC object record')
        seen.add(identity)
        path = target / name
        try:
            if (path.resolve(strict=True) != path or not path.is_file()
                    or path.stat().st_size != metadata['bytes']):
                raise ValueError(f'Redirected or resized MSVC object: {name}')
            raw = path.read_bytes()
        except (OSError, RuntimeError) as exc:
            raise ValueError(f'Unavailable MSVC object: {name}') from exc
        if len(raw) != metadata['bytes'] or sha256(raw).hexdigest() != metadata.get('sha256'):
            raise ValueError(f'Changed MSVC object: {name}')
        kind = object_kind(raw)
        if kind != expected:
            raise ValueError(f'Unexpected {kind} in {profile}: {name}')
        counts[kind] += 1
    return dict(counts)
