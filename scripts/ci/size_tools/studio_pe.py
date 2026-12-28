"""Compare the actual MSVC x64 Release EXE with the opt-in /MAP replay."""
from hashlib import sha256
from struct import unpack_from

from .windows import sections


def stamp_offsets(data):
    parts = sections(data)  # Validates signatures, section table and raw bounds.
    header, = unpack_from('<I', data, 60)
    machine, = unpack_from('<H', data, header + 4)
    size, flags = unpack_from('<HH', data, header + 20)
    optional = header + 24
    if (machine != 0x8664 or not flags & 2 or flags & 0x2000 or size < 112
            or unpack_from('<H', data, optional)[0] != 0x20b):
        raise ValueError('Expected an x64 PE32+ executable')
    count, = unpack_from('<I', data, optional + 108)
    if 112 + 8 * count > size:
        raise ValueError('PE data directories exceed the optional header')
    coff = header + 8
    if count <= 6:
        return [coff]
    rva, length = unpack_from('<II', data, optional + 112 + 6 * 8)
    if not rva and not length:
        return [coff]
    if not rva or not length or length % 28 or rva + length > 2**32:
        raise ValueError('Invalid PE debug directory')

    # The complete array must be both mapped and file-backed in one section.
    base = None
    for i, part in enumerate(parts):
        address, _, raw = unpack_from('<III', data, optional + size + i * 40 + 12)
        virtual = part['virtual_bytes']
        if address >= rva + length or address + virtual <= rva:
            continue
        delta = rva - address
        if base is not None or delta < 0 or delta + length > min(virtual, part['file_bytes']):
            raise ValueError('Ambiguous or incomplete PE debug directory')
        base = raw + delta
    if base is None:
        raise ValueError('Unmapped PE debug directory')
    if any(unpack_from('<I', data, i)[0] for i in range(base, base + length, 28)):
        raise ValueError('Invalid reserved PE debug directory characteristics')
    return [coff, *range(base + 4, base + length, 28)]


def require_no_certificate(data):
    """Check for an embedded PE certificate, not catalog signing or trust."""
    stamp_offsets(data)  # Checks x64 PE32+ and the full directory array bounds.
    header, = unpack_from('<I', data, 60)
    optional = header + 24
    count, = unpack_from('<I', data, optional + 108)
    if count > 4 and any(unpack_from('<II', data, optional + 112 + 4 * 8)):
        raise ValueError('Expected a Release executable without a PE certificate table')


def _without_stamps(data, offsets):
    stamp = data[offsets[0]:offsets[0] + 4]
    result = bytearray(data)
    for offset in offsets:
        if data[offset:offset + 4] != stamp:
            raise ValueError('PE debug timestamp does not match COFF timestamp')
        result[offset:offset + 4] = bytes(4)
    return result


def normalized_image(data: bytes) -> bytearray:
    """In-memory diagnostic copy, never a runnable or packaged replacement."""
    return _without_stamps(data, stamp_offsets(data))


def verify_relink(original: bytes, replay: bytes) -> str:
    """Require byte identity except matching per-file linker timestamps."""
    if len(original) != len(replay):
        raise ValueError('Map relink changed the PE size')
    # Never take offsets to mask from the replay. Every byte describing where
    # these fields are stored (including the RVA and size) is compared verbatim.
    offsets = stamp_offsets(original)
    before = _without_stamps(original, offsets)
    if before != _without_stamps(replay, offsets):
        raise ValueError('Map relink changed PE bytes outside linker timestamps')
    return sha256(before).hexdigest()
