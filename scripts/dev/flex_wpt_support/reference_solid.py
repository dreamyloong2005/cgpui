"""Caption-relative solid color diagrams with independent block references."""
from .reference_blocks import BODY_WIDTH, fuzzy_limits, inline_strip, reference_blocks
from .reference_css import FLEX, cascade
from .reference_source import Diagram

_REFERENCES = {"/css/reference/ref-filled-green-100px-square.xht",
               "/css/reference/ref-filled-green-100px-square-only.html",
               "/css/reference/ref-filled-green-200px-square.html",
               "/css/css-flexbox/reference/align-content-001-ref.html",
               "/css/css-flexbox/reference/justify-content-001-ref.html",
               "/css/css-flexbox/flexbox-flex-wrap-flexing-ref.html",
               "/css/css-flexbox/reference/flexbox-flex-wrap-nowrap-ref.htm",
               "/css/css-flexbox/flex-grow-001-ref.xht", "/css/css-flexbox/flex-order-ref.html"}
_SIZES = {"width", "height", "min_width", "min_height", "max_width", "max_height", "height_percent"}


def _box(style):
    if style.keys() - _SIZES - FLEX.keys() - {"fill", "display"}:
        raise ValueError("unsupported flex box offsets")
    css = " ".join(f"{k}: {v};" for k, v in style.items() if k in FLEX)
    return dict(style=css, **{k: v for k, v in style.items() if k in _SIZES})


def _container(node, boxes):
    s = node["style"]
    if s.get("display") != "flex" or not node["children"]:
        raise ValueError("expected a definite-width flex container")
    box = _box({k: v for k, v in s.items() if k not in ("border_right", "border")})
    if "width" not in box:
        if s != {"display": "flex"}:
            raise ValueError("unsupported auto-width flex container")
        box["width"] = BODY_WIDTH
    sides = ("right",) if "border_right" in s else ("top", "bottom", "left", "right")
    border = s.get("border_right") or s.get("border")
    if border:
        box.update({"border_" + side: border[0] for side in sides})
    colors = [s.get("fill")]
    children = []
    for child in node["children"]:
        if child["children"] or child["style"].get("display") not in (None, "inline-block"):
            raise ValueError("expected empty flex items")
        # As a flex item an inline-block is blockified. Its authored fallback
        # does not create an inline formatting context for this empty leaf.
        children.append(_box(child["style"]))
        colors.append(child["style"].get("fill"))
    boxes.append(dict(box, children=children))
    layer = dict(index=len(boxes) - 1, colors=colors)
    if border:
        layer["border"] = [*border, list(sides)]
    if any("order" in child["style"] for child in node["children"]):
        layer["ordered"] = True
    return layer


def _layers(diagram, boxes):
    layers = []
    for i, node in enumerate(diagram.roots):
        s = node["style"]
        if s.get("display") == "inline-block":
            layers.append(inline_strip(diagram.roots[i:]))
            break
        if "display" in s:
            layers.append(_container(node, boxes))
            continue
        if (not {"width", "height"} <= s.keys() or s["height"] <= 0 or isinstance(s.get("fill"), dict) or
                s.keys() - {"width", "height", "fill", "margin_left", "margin_top", "position", "top"}
                or ("top" in s) != ("position" in s)):
            raise ValueError("unsupported block flow")
        if node["children"]:
            if len(node["children"]) != 1 or s.keys() - {"width", "height", "fill"}:
                raise ValueError("expected one flex row inside a fixed wrapper")
            layers.append(dict(s, child=_container(node["children"][0], boxes)))
        elif not boxes or s.get("fill") is None:
            raise ValueError("expected a painted sibling after the flex row")
        else:
            layers.append(s)
    if not boxes:
        raise ValueError("missing flex container")
    return layers


def collect(path, row, ref, relation):
    if relation != "==" or ref not in _REFERENCES:
        return []
    url, = row["urls"]
    name = url.removeprefix("/css/css-flexbox/")
    if not path.as_posix().endswith("/" + name):
        raise ValueError("reftest source and manifest URL differ")
    root = path.parents[url.count("/") - 1]
    try:
        fuzzy = fuzzy_limits(row["variants"][0]["metadata"])
        test = Diagram(path, url)
        target = Diagram(root / ref.lstrip("/"), ref)
        if test.refs != row["references"] or test.caption != target.caption:
            return []
        cascade(test)
        cascade(target)
        boxes = []
        layers = _layers(test, boxes)
        expected = reference_blocks(target)
    except ValueError:
        return []
    paintable = all(not isinstance(color, dict) or not i and "border" not in layer
                    for item in layers for layer in [item.get("child", item)]
                    for i, color in enumerate(layer.get("colors", [])))
    return [dict(kind="reftest", name=name, boxes=boxes, layers=layers, diagram=paintable,
                 reference=ref, expected=expected, fuzzy=fuzzy, comparison="caption-relative-solid-rgb")]
