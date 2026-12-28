"""Build table and control native trees, preserving cell and row roles."""
from .geometry_boxes import EDGES, native_box
from .geometry_dimensions import pixels
from .geometry_text import text_fields
from .square_boxes import color

_FONT = {"font-family", "font-style", "font-size", "font-weight", "line-height"}


def _paint(style):
    behind = (style.get("display") == "table" and style.get("position") == "relative"
              and style.get("z-index") == "-1" and not style.keys() & set(EDGES))
    if (style.keys() & {"opacity", "visibility", "background-image", "outline-style"}
            or not behind and style.keys() & {"position", "z-index"}):
        raise ValueError("complex table painting")
    edges = {}
    for side in EDGES:
        key = "border-" + side
        if key + "-width" not in style:
            continue
        if style.get(key + "-style") not in ("solid", "dashed"):
            raise ValueError("unsupported cell edge")
        edges[side] = [pixels(style[key + "-width"]), color(style.get(key + "-color", "rgb(0, 0, 0)"))]
    return dict(fill=color(style.get("background-color")), edges=edges, behind=behind,
                dashed=any(style.get("border-" + k + "-style") == "dashed" for k in EDGES),
                clip=style.get("overflow-x") == style.get("overflow-y") == "hidden")


def _text(node, style):
    text = node["text"].strip(" \n\r\t\f")
    font = {k: v for k, v in style.items() if k in _FONT}
    label = dict(text=text, font=font, color=color(style.get("color", "rgb(0, 0, 0)")))
    if text == "\xa0":
        fields = text_fields(dict(node, text=" ", anonymous_run=True), font)
    elif text.endswith("\xa0") and text[:-1].isalpha() and text[:-1].isascii():
        # Preserve the advance of a trailing NBSP in a single unbroken
        # label. A space has the same glyph advance in the native shaper.
        fields = text_fields(dict(node, text=text[:-1]), font)
        if "text_em" not in fields:
            raise ValueError("unsupported fixed-width trailing space")
        # Its trailing blank contributes to layout but not painted pixels.
        # Ask the same native shaper separately for the nonblank advance.
        label["probe"] = dict(fields, measure_text=True)
        fields["text_char_" + str(len(text)-1)] = 32
    else:
        fields = text_fields(dict(node, text=text), font)
    return fields, label


def build(source, styles):
    first, nodes = source["start"], source["nodes"]
    if len(nodes) != len(styles):
        raise ValueError("incomplete table cascade")
    boxes, layers, local = [], [], {}
    for i in range(first, len(nodes)):
        node, s = nodes[i], styles[i]
        p = node["parent"]
        root = p < 0
        display = s.get("display", "block")
        if display == "none":
            if not root and not node.get("offsets") and styles[p].get("display") == "table-cell":
                continue
            raise ValueError("unsupported hidden table subtree")
        if p >= 0 and styles[p].get("display") == "flex" and s.get("vertical-align") == "middle":
            s = {k: v for k, v in s.items() if k != "vertical-align"}
        css = dict(s)
        if root:
            css.pop("margin-bottom", None)
        text = node["text"].strip(" \t\r\n\f")
        if text and (node.get("offsets") or display in {"flex", "table-row"}):
            raise ValueError("mixed table text")
        item = native_box(dict(node, text=""), css, {} if root else styles[p], root)
        ink = _paint(s)
        if node.get("fixed"):
            if item.get("table_role") != 1:
                raise ValueError("fixed layout without table")
            item["table_fixed"] = True
        if root:
            if "width" not in item or any(k.startswith("margin_") for k in item):
                raise ValueError("missing definite table panel width")
            layer = dict(ink=[], gap=pixels(s.get("margin-bottom", "0px")))
            if display == "flex":
                boxes.append(item)
                parent = -1
            elif display in ("block", "table"):
                # The synthetic row supplies the normal block's containing
                # width while preserving native block and table sizing.
                boxes.append(dict(flex=True, style="display:flex;align-items:start", width=784, children=[item]))
                layer["ink"].append(dict(fill=None, edges={}, parent=-1))
                parent = 0
            else:
                raise ValueError("unknown table panel")
            layers.append(layer)
        else:
            container, parent = local[p]
            container.setdefault("children", []).append(item)
        ink.update(parent=parent)
        local[i] = item, len(layer["ink"])
        layer["ink"].append(ink)
        if text:
            fields, label = _text(node, s)
            if item.get("table_role"):
                item.setdefault("children", []).append(fields)
                layer["ink"].append(dict(parent=local[i][1], fill=None, edges={}, label=label))
            else:
                item.update(fields)
                ink["label"] = label
    return boxes, layers
