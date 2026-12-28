"""Follow only exact x64 UNW_FLAG_CHAININFO links, never adjacent MAP addresses."""
from bisect import bisect_left
from struct import unpack_from

from .studio_msvc_ranges import mapped


def chain(image, spans, entries, starts, pc):
    """Return the observed code interval followed by its verified parent intervals."""
    i = bisect_left(starts, pc) - 1
    if i < 0 or pc >= entries[starts[i]][0]:
        raise ValueError('Return PC outside a verified x64 exception range')
    # Both the returned pc and pc-1 must be within this same half-open range.
    start = starts[i]
    ranges = []
    while True:
        end, info = entries[start]
        ranges.append((start, end))
        at = mapped(spans, info, 4)
        version_flags, _, slots, _ = unpack_from('<4B', image, at)
        flags = version_flags >> 3
        if version_flags & 7 != 1 or flags > 4:
            raise ValueError('Unsupported x64 unwind version or flags')
        # The 2-byte code slots are padded to an even count. A chained
        # record contains a full 12-byte parent, not a pointer to one.
        size = 4 + ((slots + 1) // 2) * 4
        mapped(spans, info, size + (12 if flags == 4 else 4 if flags else 0))
        if flags != 4:
            return ranges
        parent, limit, unwind = unpack_from('<III', image, at + size)
        if parent >= start or entries.get(parent) != (limit, unwind):
            raise ValueError('Unmatched or non-decreasing chained x64 unwind entry')
        start = parent
