"""Spanning and generated baseline participants in Grid Lanes intrinsic sizing."""
from . import boxes, lanes_baseline_lines as lines, measurements, reference
from .lanes_baselines import PREFIX
from .parsing_cases import case


def _physical(style):
    mode = style.get("writing-mode")
    if mode not in ("sideways-lr", "sideways-rl"):
        return style
    if style.get("text-orientation") != "sideways" or "direction" in style:
        raise ValueError("unexpected sideways baseline direction")
    # sideways-lr's inline progression is bottom-to-top. The root has
    # no text of its own; its children retain their own physical runs.
    return style | {"writing-mode": "vertical-"+mode[-2:], "direction": "rtl" if mode == "sideways-lr" else "ltr"}


def _item(layout, i, grid):
    node, s = layout.nodes[i], layout.styles[i]
    if node["tag"] != "div" or "image" in node:
        raise ValueError("expected a baseline item")
    if "::before" in s:
        if (s.keys() - {"width", "height", "grid-row-start", "font-size", "selected", "::before", "background-color"}
                or s["::before"].keys() != {"content", "display", "align", "width", "height"}):
            raise ValueError("unsupported baseline strut")
        return lines.rect(s, False) | layout.item(i, [])
    hard = layout.children[i]
    if (s.get("font-family") != "Ahem" or s.get("writing-mode") == "sideways-lr"
            or node["text"].strip(reference.SPACE) != "\0".join(["É"] * (1+len(hard)))):
        raise ValueError("expected one accented Ahem glyph per line")
    for j in hard:
        br, tag = layout.styles[j], layout.nodes[j]
        if (tag["tag"] != "br" or tag["attrs"] or br.get("display") != "inline"
                or br.keys() - lines.TEXT or any(br.get(k) != s.get(k) for k in lines.TEXT - {"display"})):
            raise ValueError("invalid intrinsic baseline break")
    physical = dict(_physical(s))
    direction = physical.pop("direction", "ltr")
    if direction != "ltr":
        raise ValueError("unexpected reversed inline run")
    short = lines.line(node | {"text": "É"}, physical, grid, False)
    if hard:
        short.update(boxes.text_run(node["text"], physical))
    if grid.get("direction") == "rtl":
        short["declarations"] += ";direction:ltr"
    return short


def panels(doc, styles, lanes):
    nodes = doc["nodes"]
    layout = measurements.Layout(nodes, styles)
    roots, wrapper = layout.children[-1], {}
    if roots == [0] and "display" not in styles[0]:
        wrapper = styles[0]
        if (wrapper.keys() - {"width", "selected"} or "width" not in wrapper or
                nodes[0]["tag"] != "div" or nodes[0]["text"].strip()):
            raise ValueError("unexpected intrinsic baseline host")
        roots = layout.children[0]
    for i in roots:
        grid = _physical(styles[i])
        if (nodes[i]["tag"] != "div" or nodes[i]["text"].strip() or
                grid.get("display") != ("grid-lanes" if lanes else "grid") or
                grid.keys() - lines.GRID - lines.VISUAL - {"margin-bottom"} or grid.keys() & lines.EDGES or
                boxes.px(grid.get("margin-bottom", "0px")) < 0):
            raise ValueError("expected a block baseline frame")
        frame = lines.rect(grid) | boxes.root_box(grid, wrapper)
        frame.update(grid_profile=1, native_baselines=True)
        children = [_item(layout, j, grid) for j in layout.children[i]]
        if not 2 <= len(children) <= 16:
            raise ValueError("unexpected baseline group size")
        css = boxes.declarations(grid, lines.GRID)
        row = case(nodes[i]["line"], "reftest", css, "lane-baseline", context=frame,
                   children=children, intrinsic_baseline=True)
        yield (wrapper, grid.get("margin-bottom")), row


def validate(row, commands):
    # These panels have precisely one opaque background per box and
    # one command per visible Ahem run, including after hard breaks.
    count = 0
    for box in (row["context"], *row["children"]):
        if "fill_r" not in box or "stroke_r" in box or "paint_label" in box:
            raise ValueError("unexpected intrinsic baseline paint")
        count += 1 + sum(key.startswith("word_") and value > 0 for key, value in box.items())
    if len(commands) != count or any(min(r[2:4]) <= 0 for r in commands):
        raise ValueError("incomplete native intrinsic baseline paint")
