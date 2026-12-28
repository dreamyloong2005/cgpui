"""Measured inline hosts with entirely forced line breaks, never used geometry."""
import re

from grid_wpt_support.harness_sources import declarations
from .geometry_boxes import EDGES, pixels

_TYPE = {"font-size", "line-height", "writing-mode", "background-color"}


def _edge(style, pattern):
    sizes = {pixels(style.get(pattern.format(s), "0px")) for s in EDGES}
    if len(sizes) != 1:
        raise ValueError("asymmetric atom host")
    return sizes.pop()


def fieldset(nodes, styles, children, root, lines):
    legend, = [i for i in children[root] if nodes[i]["tag"] == "legend"]
    content = [i for i in children[root] if i != legend]
    css = styles[legend]
    vertical = styles[root].get("writing-mode", "horizontal-tb") != "horizontal-tb"
    left, right = ("padding-top", "padding-bottom") if vertical else ("padding-left", "padding-right")
    if (nodes[legend]["attrs"] or lines(legend, children[legend]) != 1 or
            css.keys() - _TYPE - {left, right} or css[left] != css[right] or
            css.get("writing-mode") != styles[root].get("writing-mode") or not (count := lines(root, content))):
        raise ValueError("unsupported legend or fieldset content")
    return dict(legend_em=pixels(css["font-size"]), legend_inline_padding=pixels(css[left]),
                fieldset_lines=count)


def multicol(nodes, styles, children, root, lines, css):
    rules = {k.strip(): declarations(v) for k, v in re.findall(r"([^{}]+)\{([^{}]*)\}", css)}
    breaks = {"break-before": "column", "break-after": "column", "break-inside": "avoid"}
    if (nodes[root]["attrs"].get("class") != "multicol" or rules[".multicol > div"] != breaks or
            rules[".multicol"]["column-fill"] != "auto" or
            rules.keys() - {".target", ".target > div", ".multicol", ".multicol > div", "span"}):
        raise ValueError("unsupported multicol break rules")
    values, count = {}, 0
    for i in children[root]:
        node, style = nodes[i], styles[i]
        n = lines(i, children[i])
        attrs = declarations(node["attrs"].get("style", ""))
        if (not n or node["tag"] != "div" or node["attrs"].keys() - {"style"} or
                style.keys() - _TYPE or style.get("writing-mode") != styles[root].get("writing-mode")):
            raise ValueError("unsupported column content")
        if attrs.keys() == {"font-size"}:
            values[f"font_{count}"], values[f"lines_{count}"] = pixels(style["font-size"]), n
            count += 1
        elif (attrs.get("column-span") == "all" and not attrs.keys() - {"column-span", "background"}
              and i in (children[root][0], children[root][-1]) and style["font-size"] == styles[root]["font-size"]):
            values["leading_lines" if i == children[root][0] else "trailing_lines"] = n
        else:
            raise ValueError("unsupported multicol span")
    if count != int(styles[root]["column-count"]) or not 1 <= count <= 12:
        raise ValueError("expected one full column row")
    return dict(values, column_count=count)


def clamped(nodes, styles, children, root, css):
    style = styles[root]
    limit = int(style["-webkit-line-clamp"])
    if (style.get("display") != "flow-root" or limit < 1 or
            not re.search(rf"\bline-clamp:\s*{limit}\s+no-ellipsis\s*;", css)):
        raise ValueError("unsupported clamp style")

    def count(i):
        used, occupied = 0, False
        for j in children[i]:
            item, s = nodes[j], styles[j]
            if (item["attrs"] or item["text"].replace("\0", "").strip() or
                    s.keys() - _TYPE - {"display", "font-style", "width", "height", "outline-style"}
                    or s.get("line-height") != "0px" or s.get("font-size") != style["font-size"]
                    or s.get("writing-mode") != style.get("writing-mode")):
                raise ValueError("styled or measured descendant in a clamped line")
            tag = item["tag"]
            if tag == "span" and not occupied and not children.get(j) and s.get("display") == "inline-block":
                if not s.get("width") == s.get("height") == style["font-size"]:
                    raise ValueError("expected square inline atom")
                occupied = True
                used += 1
            elif tag == "br" and occupied and s.get("display") == "inline":
                occupied = False
            elif tag in ("div", "i") and not (tag == "i" and occupied) and children.get(j):
                occupied = False
                used += count(j)
            else:
                raise ValueError("unrecognized line break")
        return used

    return dict(atom_lines=count(root), line_clamp=limit)


def compact(nodes, styles, children, root, lines, css):
    node, style = nodes[root], styles[root]
    if node["tag"] == "fieldset" and style.get("display") == "flex" and node["parent"] < 0:
        if any(nodes[i]["tag"] == "legend" for i in children[root]):
            raise ValueError("flex fieldset with legend")
        return None
    if node["tag"] == "fieldset":
        fields = fieldset(nodes, styles, children, root, lines)
    elif "column-count" in style:
        fields = multicol(nodes, styles, children, root, lines, css)
    elif "-webkit-line-clamp" in style:
        fields = clamped(nodes, styles, children, root, css)
    else:
        return None
    if (node["parent"] < 0 or styles[node["parent"]].get("display") not in ("flex", "inline-flex") or
            node["text"].replace("\0", "").strip() or style.get("line-height") != "0px" or
            node["attrs"].keys() - {"data-offset-x", "data-offset-y", "class"}):
        raise ValueError("unsupported atom host")
    fields.update(inline_atom_em=pixels(style["font-size"]), atom_padding=_edge(style, "padding-{}"),
                  atom_border=_edge(style, "border-{}-width"))
    # Supply the complete atomic box via the intrinsic measurement interface;
    # keep margins and Flex item properties separate from the measured border box.
    return fields, {k: v for k, v in style.items() if not k.startswith(("border-", "padding-"))
                    and k not in ("column-count", "-webkit-line-clamp", "display")}
