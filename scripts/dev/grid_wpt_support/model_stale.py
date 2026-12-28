"""Replay reviewed grid-model keyboard/editing programs, including their captions.

The Actions.send() promises are not awaited. Execute DOMContentLoaded's
synchronous edits before the queued WebDriver input, then compare the final
paint. A snapshot taken before the actions complete would miss text edits.
"""
from hashlib import sha256
import re

from . import glyph_paint
from .parsing_cases import case

SOURCES = {
    "grid-model/grid-layout-stale-001.html": (
        "498c521c75146560fe802f2f9c084c7c0d5492f050a3303265f84f2a872e0ff6",
        "b56e30ab777a341564dbc96c1bd939c18bff1ffe12e12aaec7fd37763fb0c947"),
    "grid-model/grid-layout-stale-002.html": (
        "b84be842a558c62860c4b076d5bbeb40c619abdd4b41e5d8ba89afb844c9076f",
        "98c6b66a4e48fc8f35c7d755d042122a2324dca4d005e009fe1a85e6d1546d00"),
}


def _document(path, digest, program):
    raw = path.read_bytes()
    if sha256(raw).hexdigest() != digest:
        raise ValueError("unreviewed Grid keyboard document")
    source = raw.decode()
    caption, = re.findall(r"<p>([^<]+)</p>", source)
    grid = re.search(r'<(?:div|span) style="(display: grid;?)"', source)
    plaintext = "contenteditable=plaintext-only" in source
    ctx = dict(plaintext=plaintext)
    if not plaintext:
        # The unavailable plug-in has no content; its absolutely positioned
        # replaced box uses CSS default object sizing. No animation-name is set.
        delay, = re.findall(r"\.c1 \{ animation-delay: (\d+)s;", source)
        ctx.update(delay_seconds=int(delay), highlight='<highlight class="c1">' in source)
    keys = ""
    if program:
        if re.findall(r'keyPress\("([^"]+)"\)', source) != [r"\t", "X"]:
            raise ValueError("unexpected Grid action sequence")
        repeat = re.search(r"i != (\d+);", source)
        keys = "\t" * (int(repeat[1]) if repeat else 1) + "X"
        ctx.update(design_mode="document.designMode = 'on'" in source,
                   insert_div='execCommand("InsertHTML", false, "<div>")' in source,
                   append_highlight="appendChild(highlight)" in source)
    return case(source.count("\n", 0, grid.start()) + 1, "reftest", grid[1],
                "model-stale", context=ctx, to=keys, underlying=caption)


def pair(grid, name, ref):
    test, control = SOURCES[name]
    row = _document(grid / name, test, True)
    target = _document(grid / ref, control, False)
    return row | dict(reference=ref, reference_case=target)


def _caption(row, text):
    return row | dict(children=[dict(paint_label=True,
                                     **{f"text_char_{i}": ord(c) for i, c in enumerate(text)})])


def compare(row, data, refs):
    control = row.get("reference_case")
    if not control or len(refs) != 1 or refs[0][0] != "ok" or not refs[0][1].startswith("|"):
        return dict(status="failed", error="missing static Grid keyboard control")
    trace, sep, paint = data.partition("|")
    editable = row["context"]["plaintext"]
    # D = designMode, '-' = InsertHTML rejected without a selection,
    # F = focus traversal, + = appended sibling, i = delivered text input.
    expected = "D-FtTxiX" if editable else "+" + "tT" * 8 + "xX"
    if not sep or trace != expected:
        return dict(status="failed", error="incomplete Grid keyboard trace", actual=trace)
    text = ("X" if editable else "") + row["underlying"]
    target = _caption(control, control["underlying"])
    request = _caption(row, text) | dict(reference_case=target)
    result = glyph_paint.compare(request, paint, [("ok", refs[0][1][1:])])
    return result | dict(event_trace=trace, key_events=len(row["to"]) * 2)
