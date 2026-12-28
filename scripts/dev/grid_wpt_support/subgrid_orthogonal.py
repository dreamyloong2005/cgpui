"""Native orthogonal subgrid panels with Ahem or sideways Latin runs."""
import re

from . import boxes, diagram, glyph_paint, protocol, reference
from .parsing_cases import case


def _run(text, style, indent):
    mode = style.get("writing-mode")
    rtl = style.get("direction") == "rtl"
    if (mode not in (None, "vertical-lr", "vertical-rl") or
            style.get("display", "block") != "block" or style.get("direction") not in (None, "rtl") or
            style.keys() & {"text-orientation", "position", "word-break", "white-space"} or
            indent < 0 or indent and rtl):
        raise ValueError("unsupported orthogonal text context")
    color = reference.color(style.get("color", "rgb(0, 0, 0)"))
    if not color:
        raise ValueError("expected opaque subgrid text")
    if style.get("font-family") == "monospace":
        font = {k: v for k, v in style.items() if k not in ("writing-mode", "direction")}
        lines = text.split("\0")
        if len(lines) > 2 or not all(s.strip(reference.SPACE) for s in lines):
            raise ValueError("unexpected orthogonal hard breaks")
        run = glyph_paint.label(" ".join(lines), font)
        if len(lines) == 2:
            run["break_after"] = len(lines[0].split())
        run.update(vertical=bool(mode), vertical_rl=mode == "vertical-rl")
        diagram.put_color(run, "ink", color)
    else:
        # U+00C9 leaves one fifth of the line box transparent; underscore
        # and plain capitals in Ahem fill the whole em, including descent.
        if (not re.fullmatch(r"(?:[A-Z_]+(?:[ \t\n\r\f\0]+[A-Z_]+)*|É+)", text) or len(text) > 64 or
                style.get("font-size") != style.get("line-height")):
            raise ValueError("unexpected subgrid Ahem glyphs")
        run = boxes.text_run(text, style)
        run["min_content"] = max(run["min_content"], run["word_0"]+indent)
        run["max_content"] += indent
        if text.startswith("É"):
            run["ahem_accent"] = len(text)
        diagram.put_color(run, "glyph", color)
    return run | dict(first_indent=indent, rtl_lines=rtl)


def _walk(children):
    for child in children:
        yield child
        yield from _walk(child.get("children", []))


def _panel(nodes, styles, flush):
    if styles[0].get("display") != "grid" or nodes[0]["text"].strip(reference.SPACE):
        raise ValueError("expected a block grid panel")
    css = [dict(s) for s in styles]
    tree = [dict(n) for n in nodes]
    if (tree[-1]["text"].strip(reference.SPACE) and css[-1].get("display") == "grid"):
        # Anonymous text in a grid gets its own auto-placed item. Only
        # inherited text, writing mode and direction cross this boundary.
        fields = reference.TEXT-{"display"} | {"writing-mode", "direction", "text-indent"}
        tree.append(dict(tree[-1], tag="span", parent=len(tree)-1, attrs={}))
        tree[-2]["text"] = ""
        css.append({k: v for k, v in css[-1].items() if k in fields})
        css[-2].pop("text-indent", None)
    runs = {}
    for i, (node, style) in enumerate(zip(tree, css, strict=True)):
        if "image" in node or "text-indent" in style and node.get("offsets"):
            raise ValueError("unexpected nested orthogonal run")
        indent = reference.length(style.pop("text-indent", "0px"))
        if text := node["text"].strip(reference.SPACE):
            if node.get("offsets"):
                raise ValueError("mixed orthogonal text")
            runs[i] = _run(text, style, indent)
            node["text"] = ""
    # The same Layout conversion as empty descendants preserves placement
    # declarations and explicit horizontal-tb / ltr resets at each boundary.
    row = diagram.request(tree, css, 0, flush=flush)
    for i, box in zip(range(1, len(tree)), _walk(row["children"]), strict=True):
        if i in runs:
            box.update(runs[i])
    return row | dict(property="grid-panel", compare_baseline=False)


def _labels(rows):
    # In block flow the exported baseline does not position the next
    # sibling. Compare all advances and the complete native glyph trace.
    em = rows[0]["context"].get("em")
    if not em or any(r["context"].get("em") != em for r in rows):
        raise ValueError("different orthogonal label ems")
    frames = [dict(r["context"], template=r["declarations"], children=r["children"]) for r in rows]
    return case(rows[0]["line"], "reftest", property="counter-frames", context=dict(em=em), children=frames)


def requests(test, ref, name, flush):
    rows = []
    for a, b in zip(test, ref, strict=True):
        row, target = _panel(*a, flush), _panel(*b, flush)
        if (glyph_paint.has_labels(row) != glyph_paint.has_labels(target) or
                protocol.request(0, row) == protocol.request(0, target)):
            raise ValueError("missing independent orthogonal frames")
        rows.append(row | dict(reference=name, reference_case=target, panel_index=len(rows)))
    if not rows:
        raise ValueError("empty orthogonal document")
    if any(map(glyph_paint.has_labels, rows)):
        return [_labels(rows) | dict(reference=name, reference_case=_labels([r["reference_case"] for r in rows]))]
    return rows
