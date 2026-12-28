"""Compare each baseline flex line against a balanced multicolumn reference."""
import re

from . import boxes, lanes_baseline_flex as flex, lanes_baseline_lines as lines
from . import lanes_baseline_writing as writing, measurements, reference
from .parsing_cases import case

PATH = re.compile(r"grid-lanes/baseline/column-grid-lanes-container-baseline-00[45][ab]-ref\.html")


def _axis(style, mode, rtl):
    s = dict(style)
    if (s.pop("direction", "ltr") != ("rtl" if rtl else "ltr") or
            s.get("writing-mode", "") != mode or s.get("font-family") != "monospace"):
        raise ValueError("inconsistent baseline writing mode")
    for key in ("border-{}-width", "border-{}-style", "border-{}-color", "padding-{}"):
        if len({s.get(key.format(side)) for side in reference.SIDES}) != 1:
            raise ValueError("asymmetric baseline panel decorations")
    # As for the paired writing-mode controls, sideways panels can be
    # compared before applying the same quarter turn to both displays.
    if mode.startswith("sideways"):
        return {writing.SWAP.get(k, k): v for k, v in s.items() if k != "writing-mode"}
    return s


def _label(node, style, root, rtl, flank):
    s = dict(style)
    centered = s.get("align-items") == "center"
    if flank:
        if (s.pop("font-weight", None) != "700" or node["text"] != "Ref" or
                s.get("display") == "flex" and (not centered or s.pop("justify-content", "") != "center")):
            raise ValueError("unexpected reference label")
    elif (s.get("display") != "flex" or s.pop("text-align", None) != "center" or
            not re.fullmatch("[A-Z]", node["text"])):
        raise ValueError("expected a one-character flex item")
    if centered:
        del s["align-items"]
    item = lines.line(node, s, root, True)
    return item | dict(line_center=centered, inline_center=flank and centered,
                       label_bold=flank, rtl_word=rtl)


def _line(doc, styles, i, end, lanes, width):
    nodes = doc["nodes"]
    mode = styles[i].get("writing-mode", "")
    rtl = styles[i].get("direction") == "rtl"
    if (mode and mode not in writing.MODES or end != i+8 or end > len(nodes) or
            end < len(nodes) and nodes[end]["parent"] >= i-2 or
            any(n["tag"] != "div" or "image" in n for n in nodes[i:end]) or
            any(nodes[k]["parent"] != (i if k in (i+1, i+2, end-1) else i+2) for k in range(i+1, end)) or
            any(nodes[k]["text"].strip() for k in (i, i+2))):
        raise ValueError("expected a single decorated flex baseline line")
    root, left, tile, *items, right = [_axis(s, mode, rtl) for s in styles[i:end]]
    if (root.get("display") != "flex" or root.get("align-items") not in ("baseline", "last baseline")
            or root.get("text-decoration-line") != "underline"
            or root.keys() - lines.VISUAL - flex.GAPS - {"align-items", "margin-top", "margin-bottom"}):
        raise ValueError("unexpected flex baseline context")
    axis = dict(host_vertical=mode.startswith("vertical"), host_rl=mode == "vertical-rl", host_rtl=rtl)
    context = lines.rect(root) | axis | dict(flex_host=True, grid_profile=1, gap=flex._gap(root),
                                              last=root["align-items"] == "last baseline", auto_inline=bool(mode))
    if not mode:
        context["width"] = width - _edges(root)
    center = lines.rect(tile) | axis
    if lanes:
        if tile.get("display") != "grid-lanes" or tile.keys() - lines.GRID - lines.VISUAL:
            raise ValueError("expected a Grid Lanes subject")
        css = boxes.declarations(tile, lines.GRID)
        center.update(template=css + (";direction:rtl" if rtl else ""), native_baselines=True)
    else:
        if (tile.keys() - lines.VISUAL - {"column-count", "column-gap", "column-width"}
                or tile.get("display") or tile.get("column-count") != "2" or tile.get("column-gap") != "0px"):
            raise ValueError("expected two balanced fragments")
        flex._avoid(doc["css"], nodes[i+3:end-1])
        minimum = boxes.px(tile.get("column-width", ""))
        col = boxes.px(tile.get(boxes.inline_axis(tile), f"{minimum*2}px")) / 2
        if not 0 < minimum <= col:
            raise ValueError("column count does not fit")
        center.update(template="", columns=2, column_width=col, gap=0)
    center["children"] = [_label(n, s, tile, rtl, False)
                          for n, s in zip(nodes[i+3:end-1], items, strict=True)]
    children = [_label(nodes[i+1], left, root, rtl, True), center, _label(nodes[end-1], right, root, rtl, True)]
    return case(nodes[i]["line"], "reftest", center["template"], "lane-baseline", context=context,
                children=children, gallery_mode=mode)


def _edges(s):
    return sum(boxes.px(s.get(k, "0px")) for side in ("left", "right")
               for k in ("padding-"+side, "border-"+side+"-width"))


def panels(doc, styles, lanes):
    nodes = doc["nodes"]
    children = measurements.Layout(nodes, styles).children
    for section in children[-1]:
        strip, = children[section]
        row = styles[strip]
        parts = children[strip]
        if (len(parts) not in (2, 4) or row.get("display") != "flex" or row.get("align-items") != "flow-start"
                or row.keys() - lines.TEXT - flex.GAPS - {"align-items"}):
            raise ValueError("unexpected baseline variant gallery")
        available = 784 - _edges(styles[section]) - flex._gap(row)*(len(parts)-1)
        for k in parts:
            h, i = children[k]
            s = styles[k]
            if (nodes[h]["tag"] != "h3" or s.get("flex-grow") != "1" or s.get("flex-basis") != "0%"
                    or children[h] or h != k+1 or i != h+1 or not nodes[h]["text"].strip()
                    or any(nodes[n]["text"].strip() for n in (section, strip, k))):
                raise ValueError("unknown baseline variant label")
            width = available / len(parts) - _edges(s)
            # The inert section backgrounds, variant frames and headings
            # must agree separately; none are supplied by a Grid query.
            caption = (styles[section], row, s, styles[h], nodes[h]["text"], styles[i], width)
            yield caption, _line(doc, styles, i, i+8, lanes, width)
