"""Floated baseline grids vs independent, adjacent single-glyph inline blocks."""
from . import baseline_reference, boxes, diagram, pixels, reference, sampling
from .baseline_reference import FONT, ITEM, MARGINS, metrics
from .parsing_cases import case
from .reftest_header import caption

FRAME = FONT | MARGINS | {"width", "height", "float", "position", "background-color"}
INSET = 32


def matches(nodes, styles):
    return (nodes and nodes[0].get("tag") == "p" and any(n.get("text") == "É" for n in nodes)
            and any(s.get("float") == "left" and s.get("display") == "grid" for s in styles))


def _frames(nodes, styles, root, native):
    starts = [i for i in range(root, len(nodes)) if nodes[i]["parent"] == -1]
    if not starts or starts[0] != root or len(starts) > 32:
        raise ValueError("invalid baseline diagram series")
    for begin, end in zip(starts, [*starts[1:], len(nodes)], strict=True):
        n, s = nodes[begin], styles[begin]
        if (n["tag"] == "br" and end == begin+1 and s.get("clear") == "both"
                and s.get("display") == "inline" and not s.keys() - {"selected", "display", "clear"}):
            yield None
            continue
        if (n["tag"] != "div" or n["text"].strip(reference.SPACE)
                or s.get("display", "block") != ("grid" if native else "block")
                or s.get("position") not in (None, "relative")
                or s.get("float") != "left" or s.keys() - FRAME - (boxes.GRID if native else set())
                or not metrics(s)
                or not reference.color(s.get("background-color", "transparent"))
                or not 2 <= end-begin <= 17):
            raise ValueError("unsupported floated baseline frame")
        margins = [reference.length(s.get("margin-" + k, "0px")) for k in reference.SIDES]
        if not all(m >= 0 and m.is_integer() for m in margins):
            raise ValueError("unsupported float margins")
        if not native:
            ink = baseline_reference.layout(nodes, styles, begin, end, INSET, sum(margins[1::2]))
            yield n["line"], s, margins, ink
            continue
        children = []
        for i in range(begin+1, end):
            node, style = nodes[i], styles[i]
            if (node["tag"] != "div" or node["parent"] != begin or node["text"] != "É"
                    or style.keys() - ITEM - boxes.ITEM or not metrics(style)
                    or style.get("display", "block") != "block"
                    or style.get("direction") != s.get("direction")):
                raise ValueError("unsupported baseline inline item")
            children.append(style)
        yield n["line"], s, margins, children


def _native(frame):
    line, style, _, items = frame
    parent = {k: v for k, v in style.items() if k not in MARGINS}
    context = boxes.root_box(parent, {"width": "800px"})
    # Unbroken single-glyph floats that fit in the containing block
    # shrink to intrinsic width. Do not force a block's available width.
    context.pop("available_width", None)
    context.update(shift_x=INSET, shift_y=INSET)
    diagram.put_color(context, "fill", reference.color(style["background-color"]))
    leaves = []
    for child in items:
        box = boxes.dimensions(child) | boxes.text_run("É", child)
        if child.get("writing-mode") != parent.get("writing-mode"):
            box["declarations"] += ";writing-mode:" + child.get("writing-mode", "horizontal-tb")
        diagram.stroke(box, child, False)
        diagram.put_color(box, "glyph", reference.color(child.get("color", "rgb(0, 0, 0)")))
        box["ahem_accent"] = True
        leaves.append(box)
    return case(line, "reftest", boxes.template(parent), context=context, children=leaves)


def requests(nodes, styles, ref, css, name):
    header, start = caption(nodes, styles)
    other, first = caption(ref, css)
    tests = list(_frames(nodes, styles, start, True))
    refs = list(_frames(ref, css, first, False))
    if header != other or len(tests) != len(refs):
        raise ValueError("different baseline diagram frames")
    result = []
    for a, b in zip(tests, refs, strict=True):
        if a is None and b is None:
            continue
        if not a or not b or a[2] != b[2]:
            raise ValueError("different baseline float flow")
        row = _native(a)
        row.update(reference=name, baseline_tile=len(result), expected_rectangles=b[3],
                   float_margin_x=sum(a[2][1::2]))
        result.append(row)
    if not result:
        raise ValueError("empty baseline diagrams")
    return result


def compare(row, actual):
    expected = row["expected_rectangles"]
    if not actual or len(actual) != len(expected):
        return dict(status="failed", error="missing native baseline paint", actual=actual)
    try:
        if actual[0][2] + row["float_margin_x"] > 784:
            raise ValueError("native baseline float exceeds containing block")
        # Only square-corner opaque solid fills. Check every covered pixel
        # at 10x, including fifth-em Ahem baselines and half-pixel margins.
        def coverage(stream):
            if not all(0 <= x <= x+w < 800 and 0 <= y <= y+h < 600 for x, y, w, h, *_ in stream):
                raise ValueError("unbounded baseline tile")
            return sampling.sample([[x*10, y*10, w*10, h*10, *ink] for x, y, w, h, *ink in stream])
        native, ref = coverage(actual), coverage(expected)
        if native[0] != ref[0]:
            raise ValueError("different baseline float frames")
        if not pixels.compare([], ref, 8000, 6000)["differing_pixels"]:
            raise ValueError("blank baseline reference")
        result = pixels.compare(native, ref, 8000, 6000)
        if result["status"] == "passed":
            matte = [[0, 0, 8000, 6000, 0, 0, 0]]
            result = pixels.compare(matte + native, matte + ref, 8000, 6000)
        return result | dict(actual=actual, comparison_scale=10)
    except ValueError as error:
        return dict(status="failed", error=str(error), actual=actual)
