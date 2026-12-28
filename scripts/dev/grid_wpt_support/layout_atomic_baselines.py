"""Atomic baseline hosts: a peer inline block and one independent formatting context.

The pinned fieldsets, tables and multicolumn boxes have only empty 1em
atoms separated by forced breaks, with zero line-height. This host only
supports authored block-axis offsets; no inline paint or fragmentation.
"""
from hashlib import sha256
import re
import xml.etree.ElementTree as ET

from . import boxes
from .harness_sources import declarations
from .parsing_cases import case

DIGESTS = {
    "alignment/grid-align-baseline-multicol-001.html": "82c91a3f52f895cf543eb0425e48af14dd1e24f777030e5ba1cc41d89468d86a",
    "alignment/grid-align-baseline-multicol-002.html": "b9b386350ac793c34468e4e8fe6189ac25d1f80d98272e233c0623d37b90cff0",
    "alignment/grid-align-baseline-multicol-003.html": "ed07fdf77543e8e91cfe656a220e623c8b85298aa345459bb3aefece58be5f37",
    "alignment/grid-align-baseline-fieldset-001.html": "5f3887347ff511c1a05718387687c617a4f70d05cdf8b28d53824821934a2f33",
    "alignment/grid-align-baseline-fieldset-002.html": "204aa7838d989a84606ae5d63f3403f979092c4e2fd6fc246757ec247a8b3168",
    "alignment/grid-align-baseline-fieldset-003.html": "1e1fa30d3cbdc1bc10bcaf0de434fe5a0e1cb268c68bebf23cc362991d8e5d80",
}


def atoms(node):
    if ((node.text or "").strip() or (len(node) and len(node) % 2 == 0)
            or any(len(a) or a.attrib or a.text or (a.tail or "").strip() or a.tag != ("br" if i % 2 else "span")
                   for i, a in enumerate(node))):
        raise ValueError("expected 1em atoms with forced breaks")
    return (len(node) + 1) // 2


def pairs(source, grid, font, item_box):
    writing = grid.get("writing-mode", "horizontal-tb")
    if writing not in ("horizontal-tb", "vertical-rl", "vertical-lr"):
        raise ValueError("unsupported atomic writing mode")
    orient = dict(vertical=writing != "horizontal-tb", vertical_rl=writing == "vertical-rl")
    _, markup = source.split("""<body onload="checkLayout('.target > *')">""")
    try:
        body = ET.fromstring("<root>" + markup.replace("<br>", "<br/>") + "</root>")
    except ET.ParseError as error:
        raise ValueError("unsupported atomic baseline markup") from error
    starts = [i for i, s in enumerate(source.splitlines(), 1) if '<div class="target"' in s]
    lines = [i for i, s in enumerate(source.splitlines(), 1) if "data-offset-" in s]
    if not len(body) or len(lines) != 2 * len(body) or source.count("data-") != len(lines):
        raise ValueError("missing or extra checkLayout attributes")
    result = []
    axis = "x" if orient["vertical"] else "y"
    attribute = "data-offset-" + axis
    for n, (root, line) in enumerate(zip(body, starts, strict=True)):
        peer, item = root
        style = declarations(root.get("style", ""))
        if (root.tag != "div" or root.get("class") != "target" or set(style) != {"align-items"}
                or style["align-items"] not in ("first baseline", "last baseline")
                or peer.tag != "div" or atoms(peer) != 1):
            raise ValueError("expected one peer and one baseline host")
        style = grid | style
        children = [dict(orient, inline_atom_em=boxes.px(font)), orient | item_box(item)]
        checks = []
        for j, node in enumerate(root):
            value = node.get(attribute, "")
            if not value.isdecimal() or node.attrib.keys() - {attribute, "class"}:
                raise ValueError("expected a block-axis checkLayout offset")
            checks.append(dict(index=j+1, key=axis, value=int(value), attribute=attribute,
                               authored=value, line=lines[2*n+j], mode="offset", relative_to=0))
        result.append(case(line, "geometry", boxes.template(style), context=boxes.root_box(style, {}),
                           children=children, checks=checks))
    return result


def _fieldset(item, rules):
    field = rules["fieldset"]
    if (item.tag != "fieldset" or set(field) != {"font-size", "margin", "padding", "border"}
            or field["margin"] != "0"):
        raise ValueError("expected a marginless fieldset")
    legend, = item.findall("legend")
    if legend.attrib or atoms(legend) != 1 or (legend.tail or "").strip():
        raise ValueError("unexpected legend")
    item.remove(legend)
    lines = atoms(item)
    if not lines:
        raise ValueError("missing fieldset content")
    font = boxes.px(field["font-size"])
    # HTML UA rendering rule for legend: padding-inline: 2px.
    return dict(inline_atom_em=font, legend_em=font, legend_inline_padding=2, fieldset_lines=lines)


def _columns(item, rules):
    style = rules[".multicol"]
    if (item.tag != "div" or item.get("class") != "multicol" or (item.text or "").strip()
            or set(style) != {"columns", "column-fill", "padding", "border"} or style["column-fill"] != "auto"
            or rules[".multicol > div"] != {"break-inside": "avoid", "break-before": "column", "break-after": "column"}):
        raise ValueError("expected forced column breaks")
    values = dict(column_count=int(style["columns"]), inline_atom_em=boxes.px(rules[".target > div"]["font-size"]))
    count = 0
    for i, column in enumerate(item):
        attrs = declarations(column.get("style", ""))
        lines = atoms(column)
        if (not lines or column.tag != "div" or set(column.attrib) != {"style"} or (column.tail or "").strip()):
            raise ValueError("unsupported multicol item")
        if set(attrs) == {"font-size"}:
            values[f"font_{count}"] = boxes.px(attrs["font-size"])
            values[f"lines_{count}"] = lines
            count += 1
        elif (attrs.get("column-span") == "all" and not attrs.keys() - {"column-span", "background"}
              and i in (0, len(item) - 1)):
            values["leading_lines" if not i else "trailing_lines"] = lines
        else:
            raise ValueError("unsupported column spanner")
    if count != values["column_count"] or not 1 <= count <= 12:
        raise ValueError("expected one complete multicol row")
    return values


def extract(source):
    sheet, = re.findall(r"<style>(.*?)</style>", source, re.S)
    rules = {k.strip(): declarations(v) for k, v in re.findall(r"([^{}]+)\{([^{}]*)}", sheet)}
    grid, peer, span = rules[".target"], rules[".target > div"], rules["span"]
    if (grid.get("display") != "grid" or grid.get("grid-auto-flow") != "column"
            or grid.get("position") != "relative" or grid.get("line-height") != "0"
            or grid.keys() - {"display", "grid-auto-flow", "position", "line-height", "writing-mode",
                              "width", "inline-size", "margin", "padding"}
            or peer.keys() - {"font-size", "background"}
            or span.get("display") != "inline-block" or span.get("width") != "1em" or span.get("height") != "1em"
            or span.keys() - {"display", "width", "height", "outline", "outline-offset"}):
        raise ValueError("unsupported atomic baseline style")
    if "inline-size" in grid:
        grid[boxes.inline_axis(grid)] = grid.pop("inline-size")
    for key in ("padding", "margin"):
        if key in grid:
            length = grid.pop(key)
            grid.update({key + "-" + s: length for s in ("left", "right", "top", "bottom")})
    host = "fieldset" if "fieldset" in rules else ".multicol"
    border = re.fullmatch(r"solid (\d+px)", rules[host]["border"])
    if not border:
        raise ValueError("unsupported baseline border")
    edges = dict(atom_padding=boxes.px(rules[host]["padding"]), atom_border=boxes.px(border[1]))
    build = _fieldset if host == "fieldset" else _columns
    return pairs(source, grid, peer["font-size"], lambda item: edges | build(item, rules))


def cases(path, name):
    data = path.read_bytes()
    if sha256(data).hexdigest() != DIGESTS.get(name):
        raise ValueError("unreviewed atomic baseline fixture")
    return extract(data.decode("utf8"))
