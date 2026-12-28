"""Scope, captions and independent ordinary-block controls for local color tests."""
import re

from .reference_blocks import BODY_WIDTH, reference_blocks
from .reference_css import cascade
from .geometry_offsets import body_margins
from .geometry_dimensions import EDGES

_PREFIX = "/css/css-flexbox/"
_LOCAL = {"aspect-ratio-intrinsic-size-012", "aspect-ratio-intrinsic-size-013",
          "empty-flex-box-and-margin-collapsing", "inline-flex-column-image-load",
          "percentage-max-height-004", "flexbox-align-items-center-nested-001"}
_SHARED = {"negative-margins-001", "stretching-orthogonal-flows"}


def supports(row):
    if len(row.get("urls", [])) != 1:
        return False
    name = row["urls"][0].removeprefix(_PREFIX)
    if row["urls"][0] != _PREFIX + name:
        return False
    control = row["references"][0][0].removeprefix(_PREFIX)
    if name in ("align-items-004.htm", "align-items-006.html"):
        path = "reference/align-content-001-ref.html"
    elif name.endswith(".html") and name[:-5] in _LOCAL | _SHARED:
        path = ("reference/" if name[:-5] in _SHARED else "") + name[:-5] + "-ref.html"
    else:
        return False
    return control == path and row["references"][0] == [_PREFIX + path, "=="]


def caption(nodes):
    if not nodes or nodes[0]["tag"] != "p":
        return 0, ""
    p = nodes[0]
    text = p["text"]
    first = 1
    if p.get("offsets"):
        if len(p["offsets"]) != 1 or nodes[1]["tag"] != "strong" or nodes[1].get("offsets"):
            raise ValueError("unexpected caption markup")
        at = p["offsets"][0]
        text = text[:at] + "<strong>" + nodes[1]["text"] + "</strong>" + text[at:]
        first += 1
    return first, " ".join(text.split())


def container(styles, first):
    html, body = styles[0].get("wrapper", [{}, {}])
    if not html and body.keys() <= {"height"}:
        return body, body_margins(styles)
    # A relative body with zero margins contains the single absolute
    # flex root. Its auto position is the static origin, not an inset.
    zero = {"margin-" + k: "0px" for k in EDGES}
    if (first or html or body != dict(zero, position="relative", height=body.get("height"))
            or styles[0].get("position") != "absolute" or styles[0].get("display") != "flex"):
        raise ValueError("document box styles")
    return body, dict.fromkeys(EDGES, 0)


def blocks(target):
    if target.refs:
        raise ValueError("unexpected reference chain")
    reset = r"^\s*html,\s*body\s*\{\s*margin:\s*0;\s*padding:\s*0;\s*\}"
    reset_body = len(target.styles) == 1 and re.match(reset, target.styles[0])
    if reset_body:
        target.styles[0] = target.styles[0][reset_body.end():]
    target.styles = [re.sub(r"\bborder:\s*(\d+px) (\w+) solid\b", r"border: \1 solid \2", s)
                     for s in target.styles]
    cascade(target)
    if len(target.roots) == 1 and not target.roots[0]["children"]:
        s = target.roots[0]["style"]
        if not isinstance(s.get("fill"), int):
            raise ValueError("unpainted solid reference")
        if reset_body and s.keys() == {"width", "height", "margin_top", "fill"} and not target.caption:
            return [[0, s["margin_top"], s["width"], s["height"], s["fill"]]]
        if not reset_body and s.keys() == {"height", "fill"}:
            return [[0, 0, BODY_WIDTH, s["height"], s["fill"]]]
        if not reset_body and s.keys() == {"width", "height", "fill", "border"}:
            w, h = s["width"], s["height"]
            d, edge = s["border"]
            return [[0, 0, w+2*d, h+2*d, edge], [d, d, w, h, s["fill"]]]
    if reset_body:
        raise ValueError("unsupported margin reset")
    return reference_blocks(target)
