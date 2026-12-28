"""Reconstruct measured document, Grid and anonymous inline hosts."""
from .geometry_boxes import FLEX


def prepare(nodes, styles, source, children):
    nested = set()
    for i, n in enumerate(nodes):
        parent = n["parent"]
        if parent >= 0 and (parent in nested or styles[parent].get("display") in FLEX | {"grid"}):
            nested.add(i)
        if (source.get("outer_grid") and styles[i].get("display") == "grid"
                and i not in nested
                and not any(styles[j].get("display") == "grid" for j in children[i])):
            n["grid_root"] = True
            styles[i]["native-grid-root"] = True
        if (source.get("table_context") and n["tag"] == "div" and len(children[i]) == 1 and
                styles[children[i][0]].get("display") == "table" and
                styles[i].get("display", "block") == "block" and "width" in styles[i]):
            n.update(block_host=True, standalone_flow=True)
        if source.get("quirks"):
            n["quirks"] = True
        if not source.get("block_measurements"):
            continue
        if n["parent"] < 0 and styles[i].get("display", "block") == "block" and n["tag"] == "div":
            n.update(block_host=True, standalone_flow=True)


def _anonymous(nodes, styles):
    result, css, remap = [], [], {-1: -1}
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        remap[i] = len(result)
        current = dict(node, parent=remap[node["parent"]])
        result.append(current)
        css.append(style)
        if style.get("display") not in FLEX or not node["text"].strip(" \n\r\t\f"):
            continue
        offsets = node.get("offsets", [])
        if offsets and (len(offsets) > 1 or node["text"][offsets[0]:].strip()):
            raise ValueError("complex mixed anonymous text")
        run = node["text"].strip(" \n\r\t\f")
        if run == "\xa0":
            # NBSP does not collapse. Measure a native space with its full
            # unbreakable advance, in the inherited font.
            run = " "
        current["text"] = ""
        result.append(dict(node, parent=remap[i], attrs={}, text=run, offsets=[], anonymous_run=True))
        css.append({k: v for k, v in style.items() if k.startswith("font-") or k == "line-height"})
    return result, css


def inline_content(nodes, styles, source):
    if source.get("anonymous_items"):
        return _anonymous(nodes, styles)
    if not source.get("trailing_space"):
        return nodes, styles
    result, css, remap = [], [], {-1: -1}
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        parent = node["parent"]
        if node["tag"] == "span" and style.get("display") == "inline":
            if (parent < 0 or node["attrs"].keys() != {"id"} or node["text"] not in ("", " ") or
                    nodes[parent].get("offsets") != [len(nodes[parent]["text"])] or
                    not nodes[parent]["text"].strip() or node.get("offsets")):
                raise ValueError("unsupported mixed text run")
            result[remap[parent]].update(offsets=[], trailing_space=node["text"] == " ")
            continue
        remap[i] = len(result)
        result.append(dict(node, parent=remap[parent]))
        css.append(style)
    return result, css


def attach(box, node):
    if node.get("quirks"):
        box["quirks"] = True
    if "trailing_space" in node:
        box["text_trailing_space"] = node["trailing_space"]
    if node.get("standalone_flow"):
        box["flow_root"] = True
