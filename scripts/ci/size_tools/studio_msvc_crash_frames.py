"""Correlate the controlled x64 Dock exception's return PCs with the original PE, MAP and source."""
from bisect import bisect_left
from hashlib import sha256
import os
from pathlib import Path
import re

from .studio_msvc_files import read
from .studio_msvc_ranges import exception_table
from .studio_msvc_symbols import public_addresses
from .studio_msvc_unwind import chain
from .studio_symbols import functions


CALLS = (
    ('?raise_controlled@studio_crash@@', 'RaiseException(probe_exception_code, EXCEPTION_NONCONTINUABLE, 0, nullptr);'),
    ('?paint_panel@studio_crash@@', 'if (armed && painted == 1) raise_controlled();'),
    ('?paint@DockHost@cgpui@@', 'paint_panel(list, pane.active, pane.content);'),
    ('main', 'host.paint(list, theme, callback);'),
)


def locate(image: bytes, mapping: bytes, rvas: list[int]) -> dict[str, str]:
    """Select call bytes only after checking the original, unadjusted return addresses."""
    # The probe bounds the walk to 32 steps, including an OS frame at either end.
    if (not isinstance(rvas, list) or not len(CALLS) <= len(rvas) <= 30
            or any(type(pc) is not int or not 0 < pc < 2**32 for pc in rvas)
            or len(set(rvas)) != len(rvas)):
        raise ValueError('Invalid controlled exception return PCs')
    text, spans, table = exception_table(image)
    entries = public_addresses(image, mapping, [name.encode('ascii') for name, _ in CALLS])
    wanted = {int(address, 16): symbol for address, symbol in entries.items()}
    anchors = sorted(pc - text['image_base'] for pc, _, _ in functions(mapping, text=text))
    starts = list(table)
    found = {}
    for index, pc in enumerate(rvas):
        ranges = chain(image, spans, table, starts, pc)
        start = ranges[-1][0]
        if start not in wanted:
            if not index:
                raise ValueError('Expected the controlled raise as the first executable frame')
            continue  # std::function dispatch or CRT wrapper; not a claimed source frame.
        if sum(bisect_left(anchors, b) - bisect_left(anchors, a) for a, b in ranges) != 1:
            raise ValueError('Ambiguous function entry in a controlled exception range')
        found[hex(pc - 1)] = wanted[start]
    if list(found.values()) != list(wanted.values()):
        raise ValueError('Missing, repeated or out-of-order controlled exception frames')
    return found


def check_lines(source: Path, probe: Path, rows) -> list[dict]:
    """Rows pair each selected MAP name with the corresponding isolated symbolizer result."""
    if len(rows) != len(CALLS):
        raise ValueError('Expected four controlled exception locations')
    frames = []
    for (symbol, row), (prefix, call) in zip(rows, CALLS, strict=True):
        if (not (symbol == prefix if prefix == 'main' else symbol.startswith(prefix))
                or len(row) != 2 or row[0] != symbol):
            raise ValueError('Incorrect PDB symbol or controlled exception frame order')
        dock = prefix == '?paint@DockHost@cgpui@@'
        relative = 'src/dock/paint.cpp' if dock else 'studio_crash_probe.cpp'
        expected = (source if dock else probe) / relative
        match = re.fullmatch(r'(.+):([1-9][0-9]*):([0-9]+)', row[1])
        if not match or Path(os.path.normpath(match[1].replace('\\', '/'))) != expected:
            raise ValueError(f'Expected a controlled exception location in {relative}')
        data = read(expected)
        lines = data.decode('utf8').splitlines()
        number, column = int(match[2]), int(match[3])
        # main deliberately draws twice. The smoke pass must not count.
        sites = [i + 1 for i, text in enumerate(lines) if text.strip() == call
                 and (prefix != 'main' or (i and lines[i - 1].strip() == 'armed = true;'))]
        if sites != [number]:
            raise ValueError(f'Wrong or ambiguous exception call site: {relative}:{number}')
        frames.append(dict(function=symbol, source=relative, line=number, column=column,
                           source_sha256=sha256(data).hexdigest()))
    return frames
