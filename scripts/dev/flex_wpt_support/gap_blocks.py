"""Solid gap diagrams, including generated items, backdrops and collapse outlines."""
import re

from .position_source import cascade, declarations
from .position_style import PALETTE, px
from .reference_blocks import BODY_WIDTH, reference_blocks
from .reference_css import cascade as block_styles


def _pseudo(doc):
    """Materialize a single nested empty ::before as the first flex item."""
    generated = {}

    def extract(match):
        name = match[1]
        props = dict(declarations(match[3]))
        if (name in generated or props.pop("content", None) != '""' or props.keys() != {"height"}):
            raise ValueError("unsupported generated item")
        generated[name] = props
        return f".{name} {{" + match[2] + "}"

    pattern = r"\.([\w-]+)\s*\{([^{}]*)&::before\s*\{([^{}]*)\}\s*\}"
    doc.styles = [re.sub(pattern, extract, css) for css in doc.styles]
    cascade(doc)

    def visit(node):
        matches = [k for k in node["attrs"].get("class", "").split() if k in generated]
        if matches:
            name, = matches
            if node["style"].get("display") != "flex" or node["children"]:
                raise ValueError("unexpected pseudo-element host")
            node["children"].append(dict(style=generated[name], attrs={}, children=[]))
        for child in node["children"]:
            visit(child)

    for root in doc.roots:
        visit(root)


def _fill(s):
    if "background" in s and "background-color" in s:
        raise ValueError("mixed background declarations")
    return PALETTE[s.get("background", s.get("background-color", "transparent"))]


def _outline(s):
    if "outline" in s:
        width, kind, color = s["outline"].split()
        if kind != "solid" or px(width) <= 0:
            raise ValueError("unsupported outline")
        return [px(width), PALETTE[color]]


def _box(node, layer, parent=-1):
    s = node["style"]
    is_flex = s.get("display") == "flex"
    if parent == -1 and not is_flex:
        raise ValueError("expected block flex root")
    box, css = {}, []
    if parent >= 0 and is_flex:
        box["flex"] = True
    for k, v in s.items():
        if k in {"width", "height"} and v in ("min-content", "max-content", "fit-content"):
            box[k + "_" + v.replace("-", "_")] = True
        elif k in {"width", "height", "min-width", "max-width"}:
            box[k.replace("-", "_")] = px(v)
        elif k in {"background", "background-color"} or (parent == -1 and k == "outline"):
            continue
        elif k in {"gap", "row-gap", "column-gap", "flex", "flex-direction", "flex-wrap",
                   "flex-flow", "align-items"} or (k, v) in {("display", "flex"), ("visibility", "collapse")}:
            css.append(f"{k}: {v};")
        elif (k, v) == ("display", "inline-block"):
            box["inline_block"] = True
        elif (k, v) == ("position", "absolute") and parent >= 0 and len(s) == 1 and not node["children"]:
            box["absolute"] = True
        elif (k, v) != ("line-height", "0px"):
            raise ValueError("unexpected gap diagram property: " + k)
    if not is_flex and node["children"]:
        if s.get("line-height") != "0px" or any(
                child["style"].get("display") != "inline-block" or (i and child["separator"])
                for i, child in enumerate(node["children"])):
            raise ValueError("expected adjacent inline-blocks without line strut")
    index = len(layer)
    layer.append(None if s.get("visibility") == "collapse" else _fill(s))
    box["style"] = " ".join(css)
    if node["children"]:
        box["children"] = [_box(child, layer, index) for child in node["children"]]
    return box


def _edges(y, w, h, outline):
    if outline:
        m, color = outline
        for top in (y - m, y + h):
            yield [-m, top, w + 2*m, m, color]
        for left in (-m, w):
            yield [left, y, m, h, color]


def _collapse(target):
    """The control has no collapsed items: fixed blue blocks on one plain row."""
    cascade(target)
    ink, y = [], 0
    for root in target.roots:
        s = root["style"]
        if (s.keys() - {"display", "width", "outline", "gap"} or s.get("display") != "flex"
                or not root["children"]):
            raise ValueError("expected a fixed collapse control")
        x, h = 0, 0
        gap, w = px(s["gap"]), px(s["width"]) if "width" in s else BODY_WIDTH
        for child in root["children"]:
            t = child["style"]
            if child["children"] or t.keys() != {"width", "height", "background"}:
                raise ValueError("non-fixed collapse control")
            width, height = px(t["width"]), px(t["height"])
            if x + width > w:
                raise ValueError("control items need shrinking")
            ink.append([x, y, width, height, _fill(t)])
            h = max(h, height)
            x += width + gap
        ink.extend(_edges(y, w, h, _outline(s)))
        y += h
    return ink


def blocks(test, target, collapse):
    _pseudo(test)
    if collapse:
        expected = _collapse(target)
    else:
        block_styles(target)
        expected = reference_blocks(target)
    boxes, layers, backdrop = [], [], []
    for root in test.roots:
        s = root["style"]
        if s.get("position") == "absolute":
            if (boxes or root["children"] or s.get("z-index") != "-1" or
                    s.keys() != {"position", "z-index", "width", "height", "background-color"}):
                raise ValueError("unexpected backdrop")
            backdrop.append([0, 0, px(s["width"]), px(s["height"]), _fill(s)])
        else:
            layer = []
            boxes.append(dict(_box(root, layer), available_width=BODY_WIDTH))
            layers.append(dict(nodes=layer, outline=_outline(s)))
    if not boxes or not expected:
        raise ValueError("missing gap subject or control")
    return dict(boxes=boxes, comparison="caption-relative-solid-rgb", backdrop=backdrop, diagram=True,
                layers=layers, expected=expected)


def paint(case, results, draws=None):
    ink, offset = list(case["backdrop"]), 0
    for i, (layer, frames) in enumerate(zip(case["layers"], results, strict=True)):
        # Element::place_layout already propagates deltas to descendants.
        if draws is not None:
            ink.extend([x, offset + y, w, h, rgb] for x, y, w, h, rgb in draws[i])
        else:
            for fill, (x, y, w, h) in zip(layer["nodes"], frames, strict=True):
                if fill is not None and w and h:
                    ink.append([x, offset + y, w, h, fill])
        _, _, width, height = frames[0]
        ink.extend(_edges(offset, width, height, layer["outline"]))
        offset += height
    return ink
