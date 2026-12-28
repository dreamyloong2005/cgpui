"""Represent strictly single-line inline grids without reading browser geometry."""
from collections import defaultdict
import re

from . import boxes


def body_strut(fixture):
    """Read only a flat, unambiguous zero-origin body rule; never infer from checks."""
    if fixture.loose_text or fixture.stack or fixture.document_attrs.get("html"):
        return None
    if set(fixture.document_attrs.get("body", {})) - {"onload"}:
        return None
    css = "\n".join(fixture.css)
    # The cascade adapter doesn't retain the document's style. Strictly
    # limit the stylesheet to a body rule plus div and class selectors,
    # so no other rule can affect html, body, or generated content.
    rule = re.compile(r"\s*((?:html\s*,\s*)?body|div(?:\s*>\s*div)?|"
                      r"\.[a-zA-Z_][\w-]*(?::nth-child\(\d+\))?)\s*\{([^{}]*)\}\s*")
    pos, body = 0, None
    while pos < len(css):
        match = rule.match(css, pos)
        if not match:
            return None
        pos = match.end()
        if match[1].endswith("body"):
            if body is not None:
                return None
            body = match[2]
    if body is None:
        return None
    values = {}
    for declaration in body.split(";"):
        if not declaration.strip():
            continue
        key, _, value = declaration.partition(":")
        if key.strip() in values:
            return None
        values[key.strip()] = value.strip()
    if values.pop("margin", None) != "0" or values.pop("padding", "0") != "0":
        return None
    if values == {"font-size": "0"}:
        return 0
    if not values.keys() - {"color", "background-color"}:
        return "native"
    if set(values) == {"font"}:
        font = re.fullmatch(r"(\d+px)/1 Ahem", values["font"])
        if font:
            return boxes.px(font[1])
    return None


def body_line(nodes, styles, strut):
    """Static inline grids on one line share their first baseline.

    A zero-width Ahem run contributes the body's line strut. Multiple
    siblings require zero font size so inter-element spaces have no width.
    The comparator rejects lines exceeding the test viewport.
    """
    if strut is None or not any({"data-offset-x", "data-offset-y"} & n["attrs"].keys()
                               for n in nodes):
        return None
    roots = [s for n, s in zip(nodes, styles, strict=True) if n["parent"] < 0]
    if not roots or (len(roots) > 1 and strut):
        return None
    for s in roots:
        if s.get("display") != "inline-grid" or any(k in s for k in (
                "position", "vertical-align", "writing-mode", "direction", "order",
                "align-self", "justify-self", "float", "transform", "zoom")):
            return None
        if any(k.startswith(("grid-column-", "grid-row-", "margin-")) for k in s):
            return None
    # Keep the original nodes/styles intact for independent phase snapshots.
    host = dict(tag="div", parent=-1, line=nodes[0]["line"], text="", attrs={})
    row = {"display": "grid", "position": "relative", "grid-auto-flow": "column",
           "align-items": "baseline", "width": "max-content"}
    items = [host, *[dict(n, parent=n["parent"] + 1) for n in nodes]]
    computed = [row, *styles]
    if strut == "native":
        items.append(dict(tag="div", parent=0, line=host["line"], text="X", attrs={}))
        computed.append({"width": "0px", "native_strut": True})
    elif strut:
        items.append(dict(tag="div", parent=0, line=host["line"], text="X", attrs={}))
        size = f"{strut:g}px"
        computed.append({"width": "0px", "font-family": "Ahem",
                         "font-size": size, "line-height": size})
    return items, computed


def _line_width(style):
    return int(style["width"][:-2]) if re.fullmatch(
        r"[1-9]\d{0,4}px", style.get("width", "")) else 0


def _ahem_line(node, style, items):
    # Restrict the host to normal, horizontal text with no bidi changes,
    # padding, decoration of text, alignment, or generated content. One
    # or more ASCII blanks between siblings collapse to one em per gap.
    common = {"selected", "position", "font-size", "font-family", "line-height", "width",
              "background-color", "color"}
    borders = {f"border-{side}-{field}" for side in ("left", "top", "right", "bottom")
               for field in ("style", "color", "width")}
    if (not items or style.keys() - common - borders or style.get("position") != "relative"
            or style.get("font-family", "").lower() != "ahem"):
        return False
    em = style.get("font-size", "")
    if not re.fullmatch(r"[1-9]\d{0,2}px", em) or style.get("line-height") != em:
        return False
    advance = int(em[:-2])
    offsets = node.get("offsets", [])
    if (advance % 5 or len(offsets) != len(items) or
            not re.fullmatch(r"[ \r\n\t\f]*", node["text"]) or
            any(before >= after for before, after in zip(offsets, offsets[1:]))):
        return False
    used = advance * (len(items) - 1)
    allowed = (common | borders | boxes.GRID | {"margin-top", "margin-bottom",
                                                "padding-top", "padding-bottom", "height"})
    forbidden = {"writing-mode", "direction", "text-orientation", "border-left-width",
                 "border-right-width"}
    for child in items:
        if (child.get("display") != "inline-grid" or child.keys() - (allowed - forbidden) or
                child.get("position") not in (None, "relative") or not _line_width(child)):
            return False
        for key in ("margin-top", "margin-bottom", "padding-top", "padding-bottom", "height"):
            if key in child and not re.fullmatch(r"[1-9]\d*px", child[key]):
                return False
        used += _line_width(child)
    return used <= _line_width(style)


def _baseline_line(root, nodes, styles, children):
    # Only block-axis offsets are observed. A single nonwrapping line of
    # fixed atomic boxes, a zero strut and an inline grid is equivalent
    # along this axis to one baseline-sharing group. The grid exports its
    # own baseline; whitespace advances do not affect the measured axis.
    parent = styles[root]
    mode = parent.get("writing-mode")
    axis = "height" if mode else "width"
    common = {"writing-mode", "text-orientation", "line-height"}
    margins = {"margin-" + k for k in ("left", "right", "top", "bottom")}
    if (len(children[root]) != 3 or parent.get("position") != "relative" or not parent.get("selected")
            or parent.keys() - common - margins - {"position", "selected"}
            or mode not in (None, "vertical-lr", "vertical-rl")
            or parent.get("text-orientation") != ("sideways" if mode else None)
            or any(not re.fullmatch(r"\d+px", parent.get(k, "0px")) for k in margins)):
        return False
    left, grid, right = children[root]
    tracks = styles[grid]
    common.add("background-color")
    if (tracks.get("display") != "inline-grid" or tracks.get("grid-auto-flow") != "column"
            or tracks.keys() - common - {"display", "grid-auto-flow"} or not children[grid]):
        return False
    allowed = {"data-offset-x" if mode else "data-offset-y"}
    used = 0
    for i in (root, left, grid, right, *children[grid]):
        node, style = nodes[i], styles[i]
        if (node["tag"] != "div" or not re.fullmatch(r"[ \r\n\t\f]*", node["text"])
                or style.get("line-height") != "0px"
                or any(k.startswith("data-") and k not in allowed for k in node["attrs"])
                or (i in (left, grid, right) and (style.get("writing-mode") != mode
                    or style.get("text-orientation") != parent.get("text-orientation")))
                or (i in (left, right) and "align-self" in style)):
            return False
        if i in (root, grid):
            continue
        if (children[i] or style.keys() - common - {"display", "width", "height", "align-self"}
                or not all(re.fullmatch(r"[1-9]\d*px", style.get(k, "")) for k in ("width", "height"))
                or style.get("display") != ("inline-block" if i in (left, right) else None)):
            return False
        used += boxes.px(style[axis])
    # Reserve a full default em for each collapsed whitespace run and
    # fit even within the smaller viewport axis with body margins.
    sides = boxes.SIDES[axis]
    return used + 2 * 16 + sum(boxes.px(parent.get("margin-" + side, "0px"))
                               for side in sides) <= (584 if mode else 784)


def inline_lines(nodes, styles):
    """Lower only verified, nonwrapping block hosts to the native line adapters."""
    children = defaultdict(list)
    for i, node in enumerate(nodes):
        children[node["parent"]].append(i)
    computed = list(styles)
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        if node["parent"] >= 0:
            continue
        if _ahem_line(node, style, [styles[j] for j in children[i]]):
            computed[i] = dict(style, display="grid", ahem_line=boxes.px(style["font-size"]))
        elif _baseline_line(i, nodes, styles, children):
            computed[i] = {**style, "display": "grid", "grid-auto-flow": "column",
                           "align-items": "baseline", boxes.inline_axis(style): "max-content"}
            for j in (children[i][0], children[i][-1]):
                computed[j] = dict(styles[j], display="block")
    return computed
