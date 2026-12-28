"""Account for x64 .text using exception ranges, never distances to the next symbol."""
from bisect import bisect_left
from collections import Counter, defaultdict
import re

from .studio_msvc_ranges import text_ranges
from .studio_symbols import CIL, direct_objects, functions


def describe(image, mapping, objects, *, ltcg=False):
    """Caller first verifies the MAP relink and original EXE, including object order."""
    text = text_ranges(image)
    bases = re.findall(rb'(?m)^ Preferred load address is ([0-9a-fA-F]{16})[ \t\r]*$', mapping)
    if len(bases) != 1 or int(bases[0], 16) != text['image_base']:
        raise ValueError('Unmatched MSVC .text image base')
    sources = direct_objects(objects)
    if not sources:
        raise ValueError('Missing MSVC direct objects')
    anchors = defaultdict(list)
    for address, owner, _ in functions(mapping, ltcg=ltcg, text=text):
        anchors[address - text['image_base']].append(owner)
    if not anchors:
        raise ValueError('No MSVC .text function anchors')
    starts = sorted(anchors)
    kinds = ('no_entry', 'interior_entry', 'shared_entry', 'cil', 'other', 'ambiguous', 'direct')
    counts = dict.fromkeys(kinds, 0)
    sizes = dict.fromkeys(kinds, 0)
    by_package, by_object = Counter(), Counter()
    for start, end in text['ranges']:
        length = end - start
        # An interior label can be a different entry point. Never split a range
        # at such a label or attribute a folded address to its first owner.
        names = anchors.get(start)
        i = bisect_left(starts, start + 1)
        if i < len(starts) and starts[i] < end:
            kind = 'interior_entry'
        elif not names:
            kind = 'no_entry'
        elif len(names) > 1:
            kind = 'shared_entry'
        elif names[0] == CIL.lower():
            kind = 'cil'
        elif not (matches := sources.get(names[0])):
            kind = 'other'
        elif len(matches) > 1:
            kind = 'ambiguous'
        else:
            kind = 'direct'
            package, leaf = matches[0]
            by_package[package] += length
            by_object[f'{package}/{leaf}'] += length
        counts[kind] += 1
        sizes[kind] += length
    virtual = text['virtual_bytes']
    return dict(file_bytes=text['file_bytes'], virtual_bytes=virtual,
                file_tail_bytes=text['file_bytes'] - virtual, outside_ranges_bytes=virtual - sum(sizes.values()),
                ranges_by_kind=counts, bytes_by_kind=sizes, direct_bytes_by_package=dict(by_package),
                direct_bytes_by_object=dict(by_object))
