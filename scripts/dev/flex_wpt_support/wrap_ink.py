"""Pattern the original solid border commands; never infer a missing stroke from layout."""
from . import panel_surface, visual_pixels
from .position_style import px


def extent(frames, panel):
    both = [*frames, panel["outer"], *(rect for _, rect in panel["items"])]
    return [0, 0, max(x+w for x, _, w, _ in both), max(y+h for _, y, _, h in both)]


def render(viewport, stream, shell, keys):
    strokes = iter([shell[1], *(key[2] for key in keys)])
    tokens = iter(stream.split())
    count = int(next(tokens, ""))
    if not 1 <= count <= 128:
        raise ValueError("invalid wrap stream")
    output = []
    for _ in range(count):
        op = next(tokens, "")
        if op == "G":
            label, n = next(tokens, ""), int(next(tokens, ""))
            if not 1 <= n <= 64:
                raise ValueError("invalid wrap glyph count")
            output.append(" ".join([op, label, str(n), *(next(tokens, "") for _ in range(8*n))]))
            continue
        if op not in ("R", "B"):
            raise ValueError("invalid wrap paint")
        edge = float(next(tokens, "")) if op == "B" else 0
        x, y, w, h, rgb = visual_pixels._rect(tokens)
        if op == "R":
            output.append(" ".join(map(str, ["R", x, y, w, h, *rgb])))
            continue
        length, kind, _ = next(strokes, "").split()
        if edge != px(length) or edge < 1 or 2*edge > min(w, h):
            raise ValueError("wrong wrap stroke width")
        for rect in panel_surface.sides([x, y, w, h], [edge]*4, rgb, kind):
            output.append(" ".join(map(str, ["R", *rect[:4], *rgb])))
            if len(output) > 4096:
                raise ValueError("oversized wrap pattern")
    if next(strokes, None) is not None or next(tokens, None) is not None:
        raise ValueError("missing border or trailing wrap data")
    expanded = " ".join([str(len(output)), *output])
    return visual_pixels.render(viewport, expanded, expanded_strokes=True)
