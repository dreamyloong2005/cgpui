"""Collapse only audited one-em forced-line runs into host text metrics."""
from collections import defaultdict
from .geometry_hosts import compact
from .geometry_table_rows import row_runs


def _lines(nodes, styles, siblings, parent):
    host = styles[parent]
    if (host.get("line-height") != "0px" or host.get("display", "block") != "block" or
            nodes[parent]["text"].replace("\0", "").strip() or len(siblings) % 2 != 1):
        return None
    em = host.get("font-size", "16px")
    mode = host.get("writing-mode", "horizontal-tb")
    if mode not in ("horizontal-tb", "vertical-rl", "vertical-lr"):
        return None
    for j, i in enumerate(siblings):
        node, css = nodes[i], styles[i]
        if (node["attrs"] or node.get("offsets") or node["text"] or
                css.keys() - {"display", "line-height", "font-size", "writing-mode",
                              "width", "height", "outline-style"} or
                css.get("writing-mode", "horizontal-tb") != mode or
                css.get("font-size", "16px") != em or css.get("line-height") != "0px"):
            return None
        if j % 2:
            if node["tag"] != "br" or css.get("display") != "inline":
                return None
        elif (node["tag"] != "span" or css.get("display") != "inline-block" or
              css.get("width") != em or css.get("height") != em):
            return None
    return (len(siblings) + 1) // 2


def atomic_runs(nodes, styles, rules):
    if len(nodes) != len(styles):
        raise ValueError("missing CSS declarations")
    children = defaultdict(list)
    for index, node in enumerate(nodes):
        if node["parent"] >= 0:
            children[node["parent"]].append(index)
    lines, hosts = {}, {}
    row_runs(nodes, styles, children, lines, _lines)
    for i, siblings in list(children.items()):
        host = compact(nodes, styles, children, i, lambda parent, group: _lines(nodes, styles, group, parent), rules)
        if host:
            hosts[i] = host
            continue
        if nodes[i]["tag"] == "legend":
            if nodes[i]["parent"] not in hosts:
                raise ValueError("unexpected standalone legend")
            continue
        ancestor = nodes[i]["parent"]
        # A single ordinary inline block stays in the native Flex block
        # formatter. Grid items and hard-line hosts use the line-box API.
        if len(siblings) == 1 and (ancestor < 0 or styles[ancestor].get("display") != "grid"):
            continue
        if count := _lines(nodes, styles, siblings, i):
            lines[i] = count
    if not lines and not hosts:
        return nodes, styles
    result, css, mapping = [], [], {-1: -1}
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        if node["parent"] in lines or node["parent"] in hosts or node["parent"] not in mapping:
            continue
        mapping[i] = len(result)
        item = dict(node, parent=mapping[node["parent"]])
        if i in lines and "cell_atoms" not in node:
            item.update(atom_lines=lines[i], text="")
        if i in hosts:
            item["atom_fields"], style = hosts[i]
            item["text"] = ""
        result.append(item)
        css.append(style)
    return result, css
