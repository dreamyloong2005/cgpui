"""Check Grid 1 §10.2 / Grid 2 §11.2 against the pinned auto-margin overflow panels."""
from hashlib import sha256

from . import pixels, protocol

PIN = {
    "alignment/grid-item-auto-margins-overflow-001.html":
        ("76799af97dff195913c3dd730c64e48d0388b3b7368c68cd466b2190bfe04c37", True),
    "alignment/grid-item-auto-margins-overflow-002.html":
        ("e4c9377efc0ac1d2a49861fb186a11da974ec86cfdb70c5ea86ea767627bf4b3", False),
}
GREEN = [0, 128, 0]
RED = [255, 0, 0]
REFERENCE = [[0, 0, 100, 100, *GREEN]]
# Vary only the start margin, position and subject size in the affected axis.
CONTROLS = (("auto", "unsafe end", 100), ("0px", "unsafe end", 100),
            ("auto", "safe end", 100), ("auto", "unsafe start", 100),
            ("auto", "unsafe start", 20), ("0px", "unsafe start", 20))


def model(inline, margin, position, size):
    """Explicit green at line 1; the auto-placed red filler must be in cell 2."""
    tracks = "50px 50px" if inline else "100px;grid-template-rows:50px 50px"
    axis = "justify-self" if inline else "align-self"
    edge = "margin-left" if inline else "margin-top"
    style = f"grid-column-start:1;grid-row-start:1;{axis}:{position};{edge}:{margin}"
    child = dict(declarations=style, height=100, fill_r=0, fill_g=128, fill_b=0)
    child["width" if inline else "height"] = size
    query = dict(kind="reftest", declarations="display:grid;grid-template-columns:" + tracks,
                 property="", context=dict(width=784), children=[
                     dict(declarations="", fill_r=255, fill_g=0, fill_b=0), child])

    track = 50
    free = track - size
    # Positive space is consumed by the auto margin before alignment.
    # When negative it resolves to zero. Only safe end falls back to start.
    start = free if margin == "auto" and free > 0 else 0
    if position == "unsafe end" or position == "safe end" and free >= 0:
        start = free

    def rect(at, length):
        return [at, 0, length, 100] if inline else [0, at, 100, length]

    layers = [rect(track, track) + RED, rect(start, size) + GREEN]
    return query, layers


def panel(name, index):
    query, paint = model(PIN[name][1], *CONTROLS[0])
    comparison = pixels.compare(paint, REFERENCE)
    return dict(query, id=index, file=name, line=26, backdrop=[], expected=[],
                reference=name.replace(".html", "-ref.html"), actual=paint,
                expected_rectangles=REFERENCE, **comparison)


def _commands(inline):
    for args in CONTROLS:
        query, layers = model(inline, *args)
        geometry = [0, 0, 784, 100, *layers[0][:4], *layers[1][:4], ":", *([0]*24)]
        yield dict(query, kind="geometry"), geometry
        yield query, layers[0] + layers[1]


def verify(grid, checks):
    work, probes = [], []
    for c in checks:
        name = c.get("file")
        if name not in PIN or c["status"] != "failed" or c != panel(name, c["id"]):
            continue
        digest, inline = PIN[name]
        source = (grid/name).read_bytes() + b"\0" + (grid/c["reference"]).read_bytes()
        if sha256(source).hexdigest() != digest:
            continue
        # All four aligned edges and all paint layers must agree, not
        # just the clipped 50x100 (or 100x50) region where red shows.
        begin = len(probes)
        probes.extend(_commands(inline))
        work.append((c["id"], inline, begin, len(probes)))
    answers = protocol.run([q for q, _ in probes]) if probes else []
    if len(answers) != len(probes):
        return {}
    result = {}
    for index, inline, begin, end in work:
        if all(status == "ok" and raw.replace(":", " : ").split() == list(map(str, expected))
               for (status, raw), (_, expected) in zip(answers[begin:end], probes[begin:end], strict=True)):
            result[index] = dict(rule="overflowing-auto-margin", axis="inline" if inline else "block",
                                 spec="https://www.w3.org/TR/css-grid-2/#auto-margins",
                                 history="https://github.com/w3c/csswg-drafts/issues/5923",
                                 track=50, subject=100, free=-50, resolved_auto=0, unsafe_end=-50,
                                 safe_end=0, explicit_zero=-50, short_item_auto_start=30, short_item_zero_start=0)
    return result
