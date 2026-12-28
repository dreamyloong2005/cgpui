"""Account for linked .text bytes covered by MSVC x64 exception records.

Half-open RVA ranges are not a function census: leaf code may have no record,
and a single function may have several. No instruction or unwind decoding.
"""
from struct import unpack_from

from .studio_pe import stamp_offsets
from .windows import sections


def _layout(image, optional, image_size):
    parts = sections(image)  # Also rejects overlapping or truncated raw extents.
    optional_bytes, = unpack_from('<H', image, optional - 4)
    table = optional + optional_bytes
    headers, = unpack_from('<I', image, optional + 60)
    if not table + len(parts) * 40 <= headers <= len(image):
        raise ValueError('Invalid PE header extent')
    spans = []
    text = None
    for index, part in enumerate(parts):
        entry = table + index * 40
        rva, raw_bytes, offset = unpack_from('<III', image, entry + 12)
        virtual = part['virtual_bytes']
        if part['name'] == '.text':
            flags, = unpack_from('<I', image, entry + 36)
            if text or not flags & 0x20000000 or not 0 < virtual <= raw_bytes:
                raise ValueError('Expected one executable, fully file-backed .text')
            text = dict(text_section=index + 1, text_rva=rva, virtual_bytes=virtual, file_bytes=raw_bytes)
        end = rva + max(virtual, raw_bytes)
        if end == rva:
            continue
        if rva < headers or end > image_size or (raw_bytes and offset < headers):
            raise ValueError('Invalid PE section extent')
        spans.append((rva, end, rva + min(virtual, raw_bytes), offset))
    if text is None:
        raise ValueError('Missing .text section')
    spans.sort()
    if any(left[1] > right[0] for left, right in zip(spans, spans[1:])):
        raise ValueError('Overlapping PE section RVAs')
    return text, spans


def mapped(spans, rva, length):
    # Non-overlapping sections prove uniqueness. Neither a zero-filled tail
    # nor the file's alignment padding is valid data for these records.
    for begin, _, backed_end, offset in spans:
        if begin <= rva and rva + length <= backed_end:
            return offset + rva - begin
    raise ValueError('Unmapped or incomplete exception metadata')


def exception_table(image: bytes):
    """Preserve each complete RUNTIME_FUNCTION row for optional unwind-chain checks."""
    stamp_offsets(image)  # x64 PE32+ executable, headers and directory count.
    pe, = unpack_from('<I', image, 60)
    optional = pe + 24
    base, = unpack_from('<Q', image, optional + 24)
    size, = unpack_from('<I', image, optional + 56)
    count, = unpack_from('<I', image, optional + 108)
    if not base or base + size > 2**64 or count <= 3:
        raise ValueError('Invalid image base or missing exception directory')
    text, spans = _layout(image, optional, size)
    directory, length = unpack_from('<II', image, optional + 112 + 3 * 8)
    if not directory or directory % 4 or not length or length % 12:
        raise ValueError('Expected a nonempty x64 RUNTIME_FUNCTION array')
    offset = mapped(spans, directory, length)
    entries = {}
    last_end = text['text_rva']
    text_end = last_end + text['virtual_bytes']
    for pos in range(offset, offset + length, 12):
        start, end, unwind = unpack_from('<III', image, pos)
        if not last_end <= start < end <= text_end:
            raise ValueError('Expected ordered disjoint ranges within .text')
        if not unwind or unwind % 4:
            raise ValueError('Invalid x64 unwind RVA')
        mapped(spans, unwind, 4)
        entries[start] = (end, unwind)
        last_end = end
    return dict(image_base=base, **text), spans, entries


def text_ranges(image: bytes):
    """Return 1-based PE section number and exact start/end RVAs in table order."""
    text, _, entries = exception_table(image)
    return dict(text, ranges=[(start, end) for start, (end, _) in entries.items()])
