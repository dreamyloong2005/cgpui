"""Bind an x64 MSVC image's basename-only RSDS record to MSF 7 stream 1.

This verifies symbol identity, not the completeness of the debug information.
"""
from struct import unpack_from
from uuid import UUID

from .studio_pe import stamp_offsets
from .windows import sections


_MSF7 = b"Microsoft C/C++ MSF 7.00\r\n\x1aDS\0\0\0"


def _codeview(image, name):
    # stamp_offsets validates the PE32+ executable and debug table. Each
    # returned directory stamp is four bytes past its entry's beginning.
    entries = [stamp - 4 for stamp in stamp_offsets(image)[1:]]
    records = [at for at in entries if unpack_from("<I", image, at + 12)[0] == 2]
    if len(records) != 1:
        raise ValueError("Expected exactly one CodeView debug entry")
    size, rva, raw = unpack_from("<III", image, records[0] + 16)
    filename = name.encode("utf-8") + b"\0"
    if (size != 24 + len(filename) or not rva or rva + size > 2**32 or
            raw + size > len(image) or (raw < entries[-1] + 28 and entries[0] < raw + size)):
        raise ValueError("Invalid CodeView payload bounds")

    # AddressOfRawData and PointerToRawData must identify precisely the
    # same bytes, in a single, unambiguous, file-backed virtual section.
    header, = unpack_from("<I", image, 60)
    optional, = unpack_from("<H", image, header + 20)
    mapped = False
    for i, part in enumerate(sections(image)):
        address, _, start = unpack_from("<III", image, header + 24 + optional + 40 * i + 12)
        virtual = part["virtual_bytes"]
        if address >= rva + size or address + virtual <= rva:
            continue
        delta = rva - address
        if (mapped or delta < 0 or delta + size > min(virtual, part["file_bytes"])
                or start + delta != raw):
            raise ValueError("Ambiguous or inconsistent CodeView location")
        mapped = True
    if not mapped or image[raw:raw + 4] != b"RSDS" or image[raw + 24:raw + size] != filename:
        raise ValueError("Expected a mapped RSDS record with the exact PDB basename")
    return unpack_from("<16sI", image, raw + 4)


def _info(symbols):
    if len(symbols) < 56 or not symbols.startswith(_MSF7):
        raise ValueError("Missing MSF 7 superblock")
    size, free_map, count, length, _, index = unpack_from("<6I", symbols, 32)
    if (size not in (512, 1024, 2048, 4096, 8192, 16384, 32768)
            or free_map not in (1, 2) or size * count != len(symbols)):
        raise ValueError("Invalid MSF 7 block geometry")

    def blocks(n):
        return (n + size - 1) // size

    # Validate every referenced page, including later streams that could
    # alias the identity. MSF reserves recurring pages for the two FPMs.
    used = set()

    def claim(page):
        if not 0 < page < count or page % size in (1, 2) or page in used:
            raise ValueError("Invalid or duplicate MSF page")
        used.add(page)
        return page * size

    pages = blocks(length)
    if length < 12 or length % 4 or pages * 4 > size or length > len(symbols):
        raise ValueError("Invalid MSF directory size")
    indices = unpack_from(f"<{pages}I", symbols, claim(index))
    directory = bytearray()
    for page in indices:
        offset = claim(page)
        directory.extend(symbols[offset:offset + size])

    streams, = unpack_from("<I", directory)
    cursor = 4 + 4 * streams
    if streams < 2 or cursor > length:
        raise ValueError("Invalid MSF stream count")
    info = None
    for stream in range(streams):
        n, = unpack_from("<I", directory, 4 + 4 * stream)
        if n == 0xffffffff:  # absent stream, distinct from an empty one
            continue
        end = cursor + blocks(n) * 4
        if end > length:
            raise ValueError("Incomplete MSF stream page list")
        for at in range(cursor, end, 4):
            offset = claim(unpack_from("<I", directory, at)[0])
            if stream == 1 and at == cursor and n >= 28:
                # The fixed 28-byte information header fits in its first page.
                age, guid = unpack_from("<I16s", symbols, offset + 8)
                info = guid, age
        cursor = end
    if cursor != length or info is None:
        raise ValueError("Invalid MSF directory or missing PDB information header")
    return info


def verify_pdb(image: bytes, symbols: bytes, expected_name: str) -> dict:
    if (not isinstance(image, bytes) or not isinstance(symbols, bytes) or not isinstance(expected_name, str)
            or not expected_name.lower().endswith(".pdb") or len(expected_name) <= 4
            or any(ord(c) < 32 or c in '<>:"/\\|?*' for c in expected_name)):
        raise ValueError("Expected image and symbol bytes and a bare .pdb name")
    guid, age = _codeview(image, expected_name)
    if not any(guid) or not age or (guid, age) != _info(symbols):
        raise ValueError("Missing or mismatched RSDS and PDB GUID/age")
    return dict(guid=str(UUID(bytes_le=guid)), age=age, name=expected_name)
