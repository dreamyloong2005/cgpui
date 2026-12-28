"""Quirks-mode body Grid and Grid Lanes in the native WPT viewport."""
import re

from . import boxes, cascade, glyph_paint, reference
from .parsing_cases import case
from .reftest_header import DiagramFixture

NAME = "grid-lanes/intrinsic-sizing/grid-lanes-quirks-fill-viewport.html"
REF = NAME[:-5] + "-ref.html"
MARGINS = {"margin-" + side for side in reference.SIDES}
BLOCK = re.compile(r"\s*(html|body)\s*\{([^{}]*)\}")
RULE = re.compile(r"(?:margin\s*:\s*(?:[0-9]+px\s*){1,4}|padding\s*:\s*0px|"
                  r"background-color\s*:\s*[a-z]+|display\s*:\s*grid(?:-lanes)?)")


def source(path, grid):
    if not path.read_text(encoding="utf-8-sig").startswith("<!doctype quirks>"):
        raise ValueError("missing explicit quirks doctype")
    doc = DiagramFixture(path, grid)
    if (doc.executable or doc.special or doc.stack or doc.loose_text or doc.document_attrs or
            len(doc.nodes) != 1 or doc.nodes[0]["tag"] != "p" or doc.nodes[0]["attrs"] or
            not re.fullmatch(r"[A-Za-z]+(?: [A-Za-z]+)*\.", doc.nodes[0]["text"]) or
            len(doc.nodes[0]["text"]) > 48):
        raise ValueError("expected one plain quirks paragraph")
    # Only absolute lengths and static type selectors. Standards-mode
    # CSSOM is insufficient for quirks-only selectors or unitless lengths.
    css = rest = "\n".join(doc.css)
    for name in ("html", "body"):
        block = BLOCK.match(rest)
        if not block or block[1] != name:
            raise ValueError("unexpected quirks selector")
        rest = rest[block.end():]
        props = [s.strip() for s in block[2].split(";") if s.strip()]
        keys = {"margin", "padding", "background-color"} | ({"display"} if name == "body" else set())
        if (len(props) != len(keys) or any(not RULE.fullmatch(s) for s in props) or
                {s.partition(":")[0].strip() for s in props} != keys):
            raise ValueError("unexpected quirks declaration")
    if rest.strip():
        raise ValueError("unexpected quirks stylesheet")
    return dict(selector="*", nodes=doc.nodes, css=css, images={}, check_wrapper=True, lanes=True)


def _request(node, styles, lanes):
    if not styles or len(styles) != 1:
        raise ValueError("expected a single quirks paragraph")
    style = dict(styles[0])
    doc, body = style.pop("wrapper", ({}, {}))
    if (doc.keys() != MARGINS | {"background-color"} or body.keys() != doc.keys() | {"display"} or
            body["display"] != ("grid-lanes" if lanes else "grid") or
            style.keys() - {"selected"} != {"margin-top", "margin-bottom"}):
        raise ValueError("unexpected quirks body or paragraph style")
    edges = {k: (reference.length(doc[k]), reference.length(body[k])) for k in MARGINS}
    if any(v < 0 or not float(v).is_integer() for pair in edges.values() for v in pair):
        raise ValueError("unsupported quirks margins")
    # WHATWG Quirks §§3.6–3.7: both auto-height boxes have a floor
    # after subtracting their margins. Do not force a definite height;
    # native layout must still be able to grow to fit taller content.
    top, right, bottom, left = (sum(edges["margin-" + side]) for side in reference.SIDES)
    width, height = 800-left-right, 600-top-bottom
    paper, ink = (reference.color(s["background-color"]) for s in (doc, body))
    if min(width, height) <= 0 or not paper or not ink or ink == paper:
        raise ValueError("missing visible quirks body")
    ctx = dict(width=width, min_height=height, shift_x=left, shift_y=top,
               fill_r=ink[0], fill_g=ink[1], fill_b=ink[2])
    if lanes:
        ctx.update(grid_profile=1, lane_rows=False)
    text = node["text"]
    label = boxes.dimensions(style) | glyph_paint.label(text[:-1], style)
    label["text_char_" + str(len(text)-1)] = ord(".")
    return case(node["line"], "reftest", boxes.template(body), context=ctx, children=[label],
                backdrop=[[0, 0, 800, 600, *paper]], property="lane-quirks")


def pair(grid, name, browser):
    docs = [source(grid / path, grid) for path in (name, REF)]
    styles = cascade.computed_styles(docs, browser)
    test, target = [_request(doc["nodes"][0], css, i == 0)
                    for i, (doc, css) in enumerate(zip(docs, styles, strict=True))]
    return test | dict(reference=REF, reference_case=target)


def compare(request, value, references):
    if len(references) != 1 or references[0][0] != "ok" or not request.get("reference_case"):
        return dict(status="failed", error="missing independent quirks body layout")
    for c, trace in ((request, value), (request["reference_case"], references[0][1])):
        ctx = c["context"]
        try:
            data = list(map(float, trace.split(" G ", 1)[0].split()))
        except ValueError:
            return dict(status="failed", error="invalid native quirks body trace")
        if not (len(data) == 7 and data[:3] == [ctx["shift_x"], ctx["shift_y"], ctx["width"]]
                and ctx["min_height"] <= data[3] <= 600 and data[4:] == [ctx["fill_"+k] for k in "rgb"]):
            return dict(status="failed", error="missing or undersized quirks body fill")
    return glyph_paint.compare(request, value, references)
