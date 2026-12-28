"""Independent float panels with a hidden line block or two Ahem lines."""
import re

from . import boxes, lanes_baseline_lines as lines, measurements, reference
from .parsing_cases import case

PREFIX = "grid-lanes/baseline/grid-lanes-grid-item-"
MARGINS = {"margin-" + side for side in reference.SIDES}
INHERITED = {"writing-mode", "font-family", "font-size", "line-height", "direction", "text-orientation"}


def shell(styles):
    # The border and background belong to the common float host, not
    # to any panel. Validate them before isolating the native requests.
    wrapper = styles[0].get("wrapper")
    if not wrapper or len(wrapper) != 2:
        raise ValueError("missing float baseline wrapper")
    page, body = wrapper
    frame = {"box-sizing": "border-box", "width": "600px", "height": "600px"}
    for side in reference.SIDES:
        frame.update({f"border-{side}-width": "1px", f"border-{side}-style": "solid"})
    if any(body.get(k) != v for k, v in frame.items()):
        raise ValueError("different float canvas")
    styles[0]["wrapper"] = [page, {k: v for k, v in body.items() if k not in frame}]


def _rotate(s, mode):
    # A homogeneous sideways panel is compared before applying its
    # common quarter turn. Logical Grid lines stay in their own axes.
    if mode not in ("sideways-rl", "sideways-lr") or s.get("writing-mode") != mode or "direction" in s:
        raise ValueError("unexpected mixed rotation")
    sides = ("left", "top", "right", "bottom") if mode == "sideways-rl" else ("right", "bottom", "left", "top")
    swap = {"width": "height", "height": "width"}
    for side, target in zip(reference.SIDES, sides, strict=True):
        swap["padding-"+side] = "padding-"+target
        for prop in ("width", "style", "color"):
            swap[f"border-{side}-{prop}"] = f"border-{target}-{prop}"
    return {swap.get(k, k): v for k, v in s.items() if k != "writing-mode"}


def _item(layout, i, grid, rotation):
    nodes, styles = layout.nodes, layout.styles
    n, s = nodes[i], styles[i]
    children = layout.children[i]
    tags = [nodes[j]["tag"] for j in children]
    if (n["tag"] != "span" or "image" in n or s.get("font-size") != s.get("line-height") or
            any(layout.children[j] or nodes[j]["attrs"] or
                any(styles[j].get(k) != s.get(k) for k in INHERITED) for j in children)):
        raise ValueError("unexpected nested baseline item")
    if rotation:
        s = _rotate(s, rotation)
    text = n["text"]
    stripped = dict(s)
    content = stripped.pop("align-content", None)
    deco = stripped.pop("text-decoration-line", None)
    rtl = stripped.pop("direction", "ltr") == "rtl"
    if s.get("font-family") == "Ahem":
        if (tags != ["br"] or not re.fullmatch("[A-Z]\0[A-Z]", text)
                or deco or content not in (None, "baseline", "last baseline") or rtl):
            raise ValueError("expected two Ahem lines")
        item = lines.line(n | {"tag": "div", "text": text[0]}, stripped, grid, False)
        item.update(boxes.text_run(text, s), ahem_block=True)
        if content:
            item["declarations"] += ";align-content:"+content
        return item
    first = text == "F\0"
    if (s.get("font-family") != "monospace" or deco not in ("underline", "line-through")
            or not first and text != "\0L" or tags != (["br", "x"] if first else ["x", "br"])):
        raise ValueError("expected one decorated line and a hidden block")
    x = children[int(first)]
    if (nodes[x]["text"] != "x" or styles[x].get("visibility") != "hidden" or
            styles[x].keys() - INHERITED - {"visibility", "background-color", "selected"}):
        raise ValueError("unexpected hidden block")
    item = lines.line(n | {"tag": "div", "text": text.strip("\0")}, stripped, grid, False)
    item.update(through=deco == "line-through", hidden_block=True, hidden_before=not first, rtl_word=rtl)
    if rtl != (grid.get("direction") == "rtl"):
        item["declarations"] += ";direction:" + ("rtl" if rtl else "ltr")
    return item


def panels(doc, styles, lanes):
    nodes = doc["nodes"]
    layout = measurements.Layout(nodes, styles)
    row = 0
    if styles[0].get("font-family") == "monospace":
        for value in ("text-decoration: underline lime;", "text-decoration-thickness: 1px;",
                      "text-underline-offset: 0;", "text-decoration-skip-ink: none;"):
            if doc["css"].count(value) != 1:
                raise ValueError("unsupported text decoration")
    else:
        # Chromium's cascade drops align-content:last baseline. Recover
        # this declaration only for the two unambiguous authored rules.
        rules = re.findall(r"\.([fl]b)\s*\{\s*align-content:\s*((?:last )?baseline)\s*;", doc["css"])
        if (dict(rules) != {"fb": "baseline", "lb": "last baseline"} or len(rules) != 2
                or len(re.findall(r"align-content\s*:", doc["css"])) != 2):
            raise ValueError("ambiguous content-baseline rules")
        for node, style in zip(nodes, styles, strict=True):
            if node["tag"] != "span":
                continue
            groups = set(node["attrs"].get("class", "").split()) & {"fb", "lb"}
            if not groups:
                continue
            group, = groups
            value = dict(rules)[group]
            if "align-content" in node["attrs"].get("style", "") or style.setdefault("align-content", value) != value:
                raise ValueError("conflicting content-baseline alignment")
    for i in layout.children[-1]:
        n, s = nodes[i], styles[i]
        if n["tag"] == "br" and s.get("clear") == "both":
            row += 1
            continue
        if (n["tag"] != "div" or s.get("float") != "left" or n["text"].strip() or
                s.get("display") != ("grid-lanes" if lanes else "grid") or
                s.keys() - lines.GRID - lines.VISUAL - MARGINS - {"float"}):
            raise ValueError("unexpected float baseline panel")
        leaves = layout.children[i]
        if not 2 <= len(leaves) <= 4:
            raise ValueError("invalid float item count")
        margins = tuple(s.get("margin-"+k) for k in reference.SIDES)
        mode = s.get("writing-mode", "")
        rotation = ""
        if mode.startswith("sideways"):
            if all(styles[j].get("writing-mode") == mode for j in leaves):
                rotation = mode
                s = _rotate(s, mode)
            elif all("writing-mode" not in styles[j] for j in leaves):
                s = s | {"writing-mode": "vertical-"+mode[-2:], "text-orientation": "sideways",
                         "direction": "rtl" if mode == "sideways-lr" else "ltr"}
            else:
                raise ValueError("unexpected rotated baseline subjects")
        frame = lines.rect(s) | dict(grid_profile=1, em=boxes.px(s["font-size"]), native_baselines=True)
        css = boxes.declarations(s, lines.GRID)
        children = [_item(layout, j, s, rotation) for j in leaves]
        yield (row, margins, mode), case(n["line"], "reftest", css, "lane-baseline", context=frame,
                                         children=children, float_rotation=rotation)
