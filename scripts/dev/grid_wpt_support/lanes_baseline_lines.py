"""Text, CSS Grid declarations and controls for native Grid Lanes baseline panels."""
import re

from . import boxes, diagram, glyph_paint, reference

TEXT = reference.TEXT | {"text-decoration-line", "writing-mode", "text-orientation"}
EDGES = reference.BORDER | {"padding-" + side for side in reference.SIDES}
VISUAL = TEXT | EDGES | {"background-color", "width", "height"}
LEAF = VISUAL | boxes.ITEM | {"min-height", "min-width", "align-items", "margin-left", "margin-right",
                             "margin-top", "margin-bottom", "box-sizing", "position", "left", "top"}
GRID = boxes.GRID | {"grid-lanes-pack", "grid-lanes-direction", "fit-tolerance"}


def rect(style, root=True):
    b = boxes.dimensions(style, root)
    diagram.stroke(b, style, root)
    diagram.put_color(b, "fill", reference.color(style.get("background-color", "transparent")))
    return b


def _mode(style):
    mode = style.get("writing-mode", "horizontal-tb")
    if (mode not in ("horizontal-tb", "vertical-rl", "vertical-lr")
            or style.get("text-orientation") not in (None, "sideways")
            or style.get("text-decoration-line") not in (None, "underline")):
        raise ValueError("unsupported baseline line orientation or decoration")
    return mode


def line(node, style, container, under, *, absolute=False, column=False):
    s = dict(style)
    if (node["tag"] != "div" or s.keys() - LEAF or s.get("display") not in (None, "flex")
            or s.get("align-items") not in (None, "flow-start", "flow-end", "end")
            or ("align-items" in s and s.get("display") != "flex")
            or "aspect-ratio" in s or "order" in s):
        raise ValueError("unexpected baseline subject")
    extra = {}
    if absolute:
        if s.pop("position", None) != "absolute":
            raise ValueError("expected absolutely positioned label")
        # A sole absolutely positioned child of a row flex line defaults
        # to the content start (coordinates relative to the padding edge).
        start = container.get("padding-left", "0px") if container.get("display") == "flex" else ""
        extra.update(abs_x=boxes.px(s.pop("left", start)), abs_y=boxes.px(s.pop("top", "")))
    elif s.keys() & {"position", "left", "top", "box-sizing"}:
        raise ValueError("unexpected positioned baseline label")
    if column:
        extra["after_block"] = boxes.px(s.pop("margin-bottom", "0px"))
    for side in ("top", "bottom"):
        prop = "margin-" + side
        if prop in s and boxes.px(s[prop]) < 0:
            if container.get("display") not in ("grid-lanes", None):
                raise ValueError("negative baseline margin outside stacking context")
            extra["outside_"+side] = boxes.px(s.pop(prop))
    b = rect(s, False) | extra
    mode = _mode(s)
    if mode != _mode(container):
        b["declarations"] = ";".join(filter(None, (b["declarations"], "writing-mode:"+mode)))
    b["line_end"] = s.get("align-items") in ("end", "flow-end")
    text = node["text"].strip(reference.SPACE)
    if not text:
        return b
    color = reference.color(s.get("color", "rgb(0, 0, 0)"))
    if not color:
        raise ValueError("transparent baseline text")
    diagram.put_color(b, "ink", color)
    if s.get("font-family", "").lower() == "ahem":
        if (not re.fullmatch(r"(?:[A-Za-z0-9]+(?: [A-Za-z0-9]+)*|É+(?: É+)*)", text)
                or s.get("line-height") != s.get("font-size", "16px")):
            raise ValueError("unsupported Ahem baseline run")
        b.update(boxes.text_run(text, s), accent_words="É" in text)
        diagram.put_color(b, "glyph", color)
    else:
        if text.count("\0") == 1:
            if any(not part.strip(reference.SPACE) for part in text.split("\0")):
                raise ValueError("unsupported empty hard-break line")
            b["break_after"] = len(text.split("\0")[0].split())
            text = text.replace("\0", " ")
        b.update(glyph_paint.label(text, {k: v for k, v in s.items() if k != "writing-mode"}),
                 vertical=mode != "horizontal-tb", vertical_rl=mode == "vertical-rl")
    b["underline"] = under or s.get("text-decoration-line") == "underline"
    return b


def grid(nodes, styles, start, end, under, lanes):
    if any(s.get("grid-template-"+axis) == "subgrid" for s in styles[start+1:end] for axis in ("columns", "rows")):
        from . import lanes_baseline_subgrid
        return lanes_baseline_subgrid.tree(nodes, styles, start, end, under, lanes)
    root = styles[start]
    if (root.get("display") not in (("grid-lanes", "inline-grid-lanes") if lanes else ("grid", "inline-grid"))
            or root.keys() - GRID - VISUAL - {"position", "margin-bottom"}
            or root.get("position") not in (None, "relative")
            or nodes[start]["text"].strip(reference.SPACE)
            or start+1 != end and any(k.startswith("padding-") for k in root)):
        raise ValueError("expected a simple baseline Grid")
    _mode(root)
    frame = rect(root)
    rows = (root.get("grid-lanes-direction") == "row" or
            "grid-template-rows" in root and "grid-template-columns" not in root)
    frame.update(lane_rows=rows, template=boxes.declarations(root, GRID))
    under = under or root.get("text-decoration-line") == "underline"
    items = []
    for i in range(start+1, end):
        n, s = nodes[i], styles[i]
        if n["tag"] == "br":
            if (i <= start+1 or n["parent"] != i-1 or nodes[i-1]["text"].count("\0") != 1 or
                    n["attrs"] or s.keys() - TEXT or s.get("display") != "inline" or
                    any(s.get(k) != styles[i-1].get(k) for k in TEXT - {"display", "text-decoration-line"})):
                raise ValueError("unexpected hard baseline break")
            continue
        if n["parent"] != start or n["text"].count("\0") != int(i+1 < end and nodes[i+1]["tag"] == "br"):
            raise ValueError("nested or incomplete baseline lines")
        items.append(line(n, s, root, under))
    if len(items) > 16 or root.get("grid-lanes-direction") not in (None, "column", "row"):
        raise ValueError("unsupported baseline lane flow")
    return frame | dict(children=items)
