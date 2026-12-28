"""Auto-repeat affected by a definite minimum or a transferred aspect ratio."""
import math
import re

from . import boxes, diagram, pixels, reference
from .parsing_cases import case
from .reftest_edges import Document
from .reftest_header import caption
from .reftest_resize import PROGRAM

BASE = r"grid-lanes/track-sizing/auto-repeat/"
PATH = re.compile(BASE + r"(?:(?:row|column)-auto-repeat-00[346]|column-auto-repeat-007|"
                  r"intrinsic-auto-repeat/(?:row|column)-auto-repeat-auto-00[678])\.html")
TRACKS = {"grid-template-rows", "grid-template-columns"}


def source(path, grid):
    doc = Document(path, grid)
    if (doc.loose_text or doc.special or doc.stack or any(doc.document_attrs.values()) or len(doc.css) != 1 or
            not re.fullmatch(r"\s*\.grid-lanes\s*\{[\w\s:/,();%.\-]+\}\s*", doc.css[0])):
        raise ValueError("unexpected auto-repeat document")
    change = None
    if doc.scripts_seen:
        if (doc.scripts_seen != 1 or len(doc.scripts) != 1 or not (m := PROGRAM.fullmatch(doc.scripts[0])) or
                [i for i, n in enumerate(doc.nodes) if n["attrs"].get("id") == "target"] != [1] or
                not re.fullmatch(r"[\w:;\s-]+", doc.nodes[1]["attrs"].get("style", ""))):
            raise ValueError("expected one literal resize after offsetTop")
        change = m.groups()
    return dict(selector="*", css=doc.css[0], nodes=doc.nodes, check_wrapper=True, images={}, repeat_change=change)


def _basis(styles, index, key, change, box):
    if index == 1:
        if change:
            raise ValueError("missing resized parent")
        return None
    parent = styles[1]
    if change:
        if index != 2 or parent.keys() - {"width", "height", "selected"} or key != change[0]:
            raise ValueError("unexpected dynamic minimum basis")
        for k in ("width", "height"):
            boxes.px(parent.get(k, ""))
        box["initial_basis"] = boxes.px(parent.get(key, ""))
        return boxes.px(change[1])
    if (index != 3 or parent.keys() - {"width", "height", "selected", "background-color"} or
            styles[2].keys() - {"height", "selected"} or styles[2].get("height") != "100%" or key != "height"):
        raise ValueError("unexpected intrinsic containing block")
    if parent.get("width") != "min-content":
        box["parent_width"] = boxes.px(parent.get("width", ""))
    box["parent_height"] = boxes.px(parent.get("height", ""))
    diagram.put_color(box, "parent", reference.color(parent.get("background-color", "")))
    return box["parent_height"]


def request(nodes, styles, ref, ref_styles, name, change):
    a, start = caption(nodes, styles)
    b, first = caption(ref, ref_styles)
    if (a != b or start != 1 or first != 1 or len(ref) != 2 or ref[1]["tag"] != "div" or
            ref[1]["text"].strip() or ref[1]["parent"] != -1 or
            ref_styles[1].keys() - {"width", "height", "background-color", "selected"} or
            any(n["tag"] != "div" or "image" in n or n["parent"] != (i-1 if i > 1 else -1) or
                n["attrs"].keys() - {"id", "class", "style"} for i, n in enumerate(nodes[1:], 1))):
        raise ValueError("unexpected repeat caption or diagram")
    index, = [i for i, s in enumerate(styles) if s.get("display") == "inline-grid-lanes"]
    s = styles[index]
    key, = [k for k in ("width", "height") if "min-"+k in s]
    axis, = TRACKS & s.keys()
    if (not re.fullmatch(r"repeat\(auto-fill, (?:auto|[1-9]\d*px)\)", s[axis]) or
            s.keys() - {"display", "selected", axis, "min-"+key, "width", "height", "background-color",
                        "aspect-ratio"} or any(n["text"].strip() for n in nodes[1:index+1]) or
            len(nodes) > index+2):
        raise ValueError("unexpected auto-repeat style")
    box = dict(grid_profile=1, lane_rows=axis.endswith("rows"))
    if "aspect-ratio" in s:
        if not re.fullmatch(r"[1-9]\d* / [1-9]\d*", s["aspect-ratio"]):
            raise ValueError("expected an explicit preferred ratio")
    elif (key != ("height" if box["lane_rows"] else "width") or
          ("width" if box["lane_rows"] else "height") not in s):
        raise ValueError("expected a single definite stacking size")
    basis = _basis(styles, index, key, change, box)
    minimum = s["min-"+key]
    if basis is not None and re.fullmatch(r"\d+%", minimum):
        box.update(basis=basis)
        box["min_"+key+"_percent"] = int(minimum[:-1])
    elif basis is None:
        box["min_"+key] = boxes.px(minimum)
    else:
        raise ValueError("missing percentage minimum")
    for dimension in ("width", "height"):
        if dimension in s:
            box[dimension] = boxes.px(s[dimension])
    diagram.put_color(box, "fill", reference.color(s.get("background-color", "")))
    children = []
    if len(nodes) == index+2:
        leaf = styles[-1]
        if (leaf.keys() - {"visibility", "width", "height", "selected"} or
                nodes[-1]["text"].strip() and leaf.get("visibility") != "hidden"):
            raise ValueError("unexpected painted auto-repeat child")
        children.append({k: boxes.px(leaf.get(k, "")) for k in ("width", "height")})
    expected = reference.rectangles(ref[1:], ref_styles[1:])
    if (not expected or "fill_r" not in box or any(v < 0 or not math.isfinite(v) for v in box.values())
            or any(not math.isfinite(v) or v <= 0 for child in children for v in child.values())):
        raise ValueError("expected painted repeat comparison")
    return case(nodes[index]["line"], "reftest", boxes.template(s), "lane-repeat", context=box,
                children=children, to=boxes.declarations(s, {"aspect-ratio"}), reference=name,
                expected_rectangles=expected)


def compare(request, value, references):
    ctx = request["context"]
    snapshots = value.split(" | ")
    if references or len(snapshots) != 1 + ("initial_basis" in ctx):
        return dict(status="failed", error="missing native auto-repeat layout flush")
    frames = []
    for trace in snapshots:
        try:
            fields = list(map(float, trace.split()))
        except ValueError:
            return dict(status="failed", error="invalid auto-repeat trace")
        if (not all(map(math.isfinite, fields)) or len(fields) != (14 if "parent_r" in ctx else 7) or
                fields[-7:-5] != [0, 0] or
                fields[-3:] != [ctx["fill_"+k] for k in "rgb"] or min(fields[-5:-3]) <= 0):
            return dict(status="failed", error="missing auto-repeat fill")
        if "parent_r" in ctx and fields[:7] != [0, 0, ctx.get("parent_width", fields[-5]),
                                               ctx["parent_height"], *(ctx["parent_"+k] for k in "rgb")]:
            return dict(status="failed", error="missing auto-repeat holder")
        frames.append([fields[i:i+7] for i in range(0, len(fields), 7)])
    expected = request["expected_rectangles"]
    try:
        verdict = pixels.compare(frames[-1], expected)
    except ValueError as error:
        return dict(status="failed", error=f"invalid repeat paint: {error}")
    return verdict | dict(actual=frames[-1], snapshots=frames, expected_rectangles=expected)
