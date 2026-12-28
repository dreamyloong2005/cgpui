"""CSS Sizing 3 §5.2.1: cyclic percentages of replaced items, in either axis."""
from hashlib import sha256

from . import pixels, protocol

REF = "../reference/ref-filled-green-100px-square-only.html"
PIN = {
    "grid-items/replaced-element-016.tentative.html":
        ("cc91975bd2db019ab86bfc8d5f19dbb6757be0fe0bf4d9e16003ebcd65d1815f", 100),
    "grid-items/replaced-element-017.tentative.html":
        ("011e23aef77d203e79400f54ff95dd3e350391d8201f03f722bb89e4e29dbc04", 200),
}


def panel(name, index):
    _, side = PIN[name]
    child = dict(declarations=f"aspect-ratio:auto {side} / {side}", scrollable_x=False, scrollable_y=False,
                 image_width=side, image_height=side, image_canvas=True, fill_r=0, fill_g=128, fill_b=0)
    if side == 100:
        child["height_percent"] = 100
    else:
        child["declarations"] += ";max-height:50%"
    square = [[0, 0, 100, 100, 0, 128, 0]]
    return dict(id=index, file=name, line=11, kind="reftest", declarations="display:grid;grid-template-rows:min-content",
                property="", expected=[], context=dict(width=784), children=[child], reference=REF,
                backdrop=[], actual=[], expected_rectangles=square, **pixels.compare([], square))


def measured(side, answers):
    # The cyclic minimum is 0; no transferred definite minimum is present.
    # Setting the row to the natural height instead must make the original
    # percentage resolve to 100px. Verify both boxes and full paint in
    # addition to the track list so that missing paint alone is not proof.
    if len(answers) != 6 or any(status != "ok" for status, _ in answers):
        return False
    for i, (track, size) in enumerate(((0, 0), (side, 100))):
        read, geometry, paint = [value for _, value in answers[3*i:3*i+3]]
        stream = [0, 0, 784, track, 0, 0, size, size, ":", *([0]*16)]
        if (read != f"{track}px" or geometry.replace(":", " : ").split() != list(map(str, stream))
                or paint != ("0 0 100 100 0 128 0" if size else "")):
            return False
    return True


def verify(grid, checks):
    work, probes = [], []
    for c in checks:
        name = c.get("file")
        if name not in PIN or c["status"] != "failed" or c != panel(name, c["id"]):
            continue
        digest, side = PIN[name]
        if sha256((grid/name).read_bytes() + b"\0" + (grid/REF).read_bytes()).hexdigest() != digest:
            continue
        work.append((c["id"], side))
        for query in (c, dict(c, declarations=f"display:grid;grid-template-rows:{side}px")):
            probes.extend((dict(query, kind="resolved", property="grid-template-rows"),
                           dict(query, kind="geometry"), query))
    answers = protocol.run(probes) if probes else []
    if len(answers) != len(probes):
        return {}
    return {index: dict(rule="cyclic-replaced-block-percentage",
                        spec="https://www.w3.org/TR/css-sizing-3/#intrinsic-contribution",
                        issue="https://github.com/w3c/csswg-drafts/issues/12133",
                        cyclic_row="0px", control_row=f"{side}px", control_canvas="100px square")
            for i, (index, side) in enumerate(work) if measured(side, answers[6*i:6*i+6])}
