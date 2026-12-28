"""Exact vector viewport comparisons for CSS Grid's SVG stretch reftests."""
import math
import re

from . import boxes, diagram, image_changes, reference
from .parsing_cases import case
from .reftest_header import DiagramFixture, stylesheet

PATH = re.compile(r"alignment/grid-item-(?:aspect-ratio-stretch-[1-4]|no-aspect-ratio-stretch-[1-6])(?:-ref)?\.html")
_SOURCE = re.compile(r"""var url = 'data:image/svg\+xml,(<svg [^'\\\n]+</svg>)'""")
_ASSIGN = """var imgs = document.querySelectorAll('img');
for (var i = 0; i < imgs.length; ++i) {
var img = imgs[i];
img.src = url;
}"""
_SVG = re.compile(r'<svg xmlns="http://www.w3.org/2000/svg"(?: width="(\d{1,3})px")?(?: height="(\d{1,3})px")?'
                  r'(?: viewBox="0 0 ([1-9]\d{0,2}) ([1-9]\d{0,2})")?>'
                  r'(<circle cx="50%" cy="50%" r="50%" fill="blue"/>)?</svg>')
_MARGINS = {"margin-" + side for side in reference.SIDES}
_FRAME = {"width", "height", "background-color", "display", "vertical-align", "line-height", "selected"} | _MARGINS
_TRACKS = {"grid-template-columns", "grid-template-rows"}
_BASE = {"line-height": "0px", "overflow-x": "clip", "overflow-y": "clip", "selected": True}
_AXES = ("width", "height")


def vector(svg):
    if not (match := _SVG.fullmatch(svg)):
        raise ValueError("expected a complete inert SVG circle or empty SVG")
    metrics = {k: int(v) for k, v in zip(("natural_width", "natural_height", "view_width", "view_height"),
                                        match.groups()[:4], strict=True) if v is not None}
    if metrics.get("natural_width") and metrics.get("natural_height"):
        raise ValueError("two positive dimensions supply a natural ratio, not a fallback")
    # Width/height are intrinsic sizing inputs. The concrete image viewport,
    # viewBox transform and drawing completely specify this restricted SVG.
    return metrics, match.groups()[2:]


class EmptySvg(DiagramFixture):
    tags = {"div", "svg"}

    def handle_starttag(self, tag, attrs):
        if tag == "svg" and any(k != "class" for k, v in attrs):
            raise ValueError("only class names are supported on empty SVG")
        super().handle_starttag(tag, attrs)
        if tag == "svg":
            self.nodes[-1]["empty_svg"] = "http://www.w3.org/2000/svg"


def _inline(path, grid):
    doc = EmptySvg(path, grid)
    if (doc.stack or doc.executable or doc.special or doc.document_attrs or doc.loose_text or
            len(doc.nodes) != 8 or len(doc.css) != 1 or
            any(n["text"].strip(reference.SPACE) or
                (n["tag"], n["parent"]) != (("svg", i-1) if i % 2 else ("div", -1))
                for i, n in enumerate(doc.nodes))):
        raise ValueError("expected four empty inline SVG panels")
    return dict(selector="*", css=stylesheet(doc.css), nodes=doc.nodes, check_wrapper=True, vector=True,
                images={"svg": '<svg xmlns="http://www.w3.org/2000/svg"></svg>'})


def source(path, grid):
    html = path.read_text(encoding="utf-8")
    if "<svg" in html and "<script" not in html:
        return _inline(path, grid)
    doc = image_changes.Pending(path, grid)
    if (doc.stack or doc.special or doc.document_attrs or doc.loose_text or
            len(doc.scripts) != 1 or len(doc.nodes) != 8 or len(doc.css) != 1 or
            any(n["text"].strip(reference.SPACE) or n.get("attrs", {}).keys() - {"style", "class"} or
                (n["tag"], n["parent"]) != (("img", i-1) if i % 2 else ("div", -1))
                for i, n in enumerate(doc.nodes))):
        raise ValueError("expected four one-image panels")
    lines = [s.strip(" \t") for s in doc.scripts[0].split("\n") if s.strip(" \t")]
    if len(lines) != 6 or "\n".join(lines[1:]) != _ASSIGN or not (match := _SOURCE.fullmatch(lines[0])):
        raise ValueError("unsupported image assignment loop")
    vector(match[1])
    css = stylesheet(doc.css)
    if not re.fullmatch(r"(?:\s*(?:div|img|body|\.align|\.justify)\s*\{[\w\s:;/%.-]*\}\s*)+", css):
        raise ValueError("unsupported SVG panel cascade")
    return dict(selector="*", css=css, nodes=doc.nodes, images={"svg": match[1]}, check_wrapper=True, vector=True)


def _panel(nodes, styles, i, fixed):
    frame, leaf = styles[i:i+2]
    if nodes[i+1].get("empty_svg"):
        if leaf.get("overflow-x") != "hidden" or leaf.get("overflow-y") != "hidden":
            raise ValueError("unexpected inline SVG overflow")
        leaf = leaf | {"overflow-x": "clip", "overflow-y": "clip"}  # no descendants to clip
        if fixed:
            if "vertical-align" in frame:
                raise ValueError("unexpected inline-block baseline")
            # Equal height, no in-flow line boxes and a zero body strut:
            # the bottom margin baselines align, so the common tops align.
            frame = frame | {"vertical-align": "top"}
    if (frame.keys() - _FRAME - (set() if fixed else _TRACKS) or
            not _FRAME <= frame.keys() or frame["line-height"] != "0px" or frame["vertical-align"] != "top" or
            frame["display"] != ("inline-block" if fixed else "inline-grid") or
            not _BASE.items() <= leaf.items() or leaf.keys() - _BASE.keys() - {"background-color"} -
            (set(_AXES) if fixed else {"align-self", "justify-self"})):
        raise ValueError("unexpected vector panel context")
    if any(not reference.length(frame[k]).is_integer() or reference.length(frame[k]) < 0 for k in _MARGINS):
        raise ValueError("unexpected vector panel margins")
    return {k: v for k, v in frame.items() if k in _FRAME - {"display"}}, nodes[i].get("space_before")


def _reference(frame, leaf, metrics):
    size = {k: reference.length(leaf[k]) for k in _AXES if k in leaf}
    if len(size) == 1 and "view_width" in metrics:
        axis, other = _AXES if "width" in size else _AXES[::-1]
        size[other] = size[axis] * metrics["view_"+other] / metrics["view_"+axis]
    if len(size) != 2 or min(size.values()) < 0:
        raise ValueError("unknown SVG reference viewport")
    w, h = (reference.length(frame[k]) for k in _AXES)
    if not (w > 0 and h > 0 and reference.color(frame["background-color"])):
        raise ValueError("missing vector panel background")
    fills = reference.frame(frame, 0, 0, w, h, [0]*4)
    bounds = [0, 0, size["width"], size["height"]]
    fills.extend(reference.frame(leaf, *bounds, [0]*4))
    return dict(fills=fills, viewport=bounds)


def requests(nodes, styles, ref, css, name, test_svg, ref_svg, wrappers):
    if any(w != [{}, {"line-height": "0px"}] for w in wrappers) or not (test_svg and ref_svg):
        raise ValueError("different vector panel line contexts")
    metrics, shape = vector(test_svg)
    target, match = vector(ref_svg)
    if nodes[1].get("empty_svg") != ref[1].get("empty_svg"):
        raise ValueError("incompatible vector panel types")
    if shape != match:
        raise ValueError("different vector drawing or SVG viewBox")
    rows = []
    for i in range(0, 8, 2):
        frame, leaf = styles[i:i+2]
        if _panel(nodes, styles, i, False) != _panel(ref, css, i, True):
            raise ValueError("different vector panel geometry or line breaks")
        if not shape[-1] and ("background-color" not in leaf or "background-color" not in css[i+1]):
            raise ValueError("empty SVG without a visible box")
        panel = boxes.dimensions(frame, root=True)
        diagram.put_color(panel, "fill", reference.color(frame["background-color"]))
        child = dict(boxes.dimensions(leaf), **metrics)
        diagram.put_color(child, "fill", reference.color(leaf.get("background-color", "transparent")))
        control = css[i+1]
        if nodes[i+1].get("empty_svg"):
            if any(css[i][k] != css[0][k] for k in ("height", *_MARGINS)):
                raise ValueError("different inline-block line boxes")
            # Neither an intrinsic dimension nor a preferred ratio is
            # available. CSS Images default object size supplies each
            # missing dimension of the reference; never set the Grid item.
            control = {"width": "300px", "height": "150px"} | control
            child.pop("hidden", None)
        expected = _reference(css[i], control, target)
        rows.append(case(nodes[i]["line"], "reftest", boxes.template(frame), "vector-image",
                         context=panel, children=[child], to=test_svg, panel_index=i//2,
                         reference=name, vector_reference=expected))
    return rows


def compare(row, data, references):
    try:
        fills, viewport = data.split(" I ")
        numbers = list(map(float, fills.split()))
        bounds = list(map(float, viewport.split()))
        if (references or len(numbers) not in (7, 14) or len(bounds) != 4 or
                not all(map(math.isfinite, numbers+bounds)) or min(bounds[2:]) < 0):
            raise ValueError("invalid vector command stream")
        actual = dict(fills=[numbers[j:j+7] for j in range(0, len(numbers), 7)], viewport=bounds)
    except ValueError as error:
        return dict(status="failed", error=str(error))
    expected = row["vector_reference"]
    return dict(status="passed" if actual == expected else "failed", actual=actual, reference_paint=expected,
                comparison="exact native SVG viewport, vector drawing and ordered fills")
