"""Native Grid panels with text, ratio-dependent widths and replaced images."""
import re

from . import glyph_paint, protocol, reference

GRIDS = ("grid", "inline-grid")
FONT = {"selected", "font-family", "font-size", "line-height"}


def reader(nodes, styles):
    if styles[0].get("display") in GRIDS and "column-count" in styles[0]:
        return _multicol
    if len(nodes) < 2:
        return None
    if (len(nodes) > 2 and nodes[1]["parent"] == 0 and nodes[1]["tag"] == "img" and
            styles[0].get("display") == "inline-grid" and nodes[2]["parent"] == -1 and
            styles[2].keys() == {"height", "selected"}):
        return _images
    if nodes[1]["parent"] == 0 and styles[1].get("display") in GRIDS and not styles[0].get("display"):
        if (len(nodes) == 2 and "aspect-ratio" in styles[1] and "width" in styles[0] and
                styles[1].get("font-family") == "Ahem" and nodes[1]["text"].strip(reference.SPACE)):
            return _centered
        if ("margin-bottom" in styles[0] and styles[0].get("font-family") == "monospace" and
                any("aspect-ratio" in s for s in styles[2:])):
            return _rows
    return None


def _rows(nodes, styles, build, flush):
    i = 0
    while i < len(nodes):
        outer = nodes[i]
        if (outer["parent"] != -1 or outer["tag"] != "div" or outer["text"].strip(reference.SPACE)
                or styles[i].keys() - FONT - {"margin-bottom"} or "image" in outer
                or reference.length(styles[i].get("margin-bottom", "")) < 0 or i+2 >= len(nodes)):
            raise ValueError("expected a simple label row")
        root = nodes[i+1]
        host = styles[i+1]
        if (root["parent"] != i or root["tag"] != "div" or root["text"].strip(reference.SPACE)
                or "image" in root or host.get("display") not in GRIDS or host.keys() - FONT -
                {"width", "display", "grid-template-columns", "grid-auto-flow", "background-color"}):
            raise ValueError("unsupported label Grid")
        tree = [dict(root, parent=-1)]
        j = i+2
        while j < len(nodes) and nodes[j]["parent"] == i+1:
            n = nodes[j]
            if (n["tag"] != "div" or "image" in n or not n["text"].strip(reference.SPACE) or
                    styles[j].keys() - FONT - {"width", "height", "aspect-ratio", "background-color", "justify-self"}):
                raise ValueError("unsupported label item")
            tree.append(dict(n, parent=0))
            j += 1
        if len(tree) == 1:
            raise ValueError("empty label row")
        yield build(tree, styles[i+1:j], [0]*4, flush), (styles[i], host["display"])
        i = j


def _multicol(nodes, styles, build, flush):
    for node, style in zip(nodes, styles, strict=True):
        s = dict(style)
        count = s.pop("column-count", None)
        if (node["tag"] != "div" or node["parent"] != -1 or "image" in node or node.get("has_comment")
                or not node["text"].strip(reference.SPACE) or s.get("display") not in GRIDS
                or s.keys() - {"display", "width", "column-gap", "background-color", "selected"}):
            raise ValueError("unsupported anonymous text Grid")
        # A contiguous non-whitespace run generates a single anonymous item.
        tree = [dict(node, text=""), dict(node, parent=0, attrs={})]
        row = build(tree, [s, {}], [0]*4, flush)
        if count is not None:
            if not re.fullmatch(r"[1-9]\d*", count):
                raise ValueError("invalid multicolumn count")
            row["declarations"] += ";column-count:"+count
        yield row, (s["display"], node.get("space_before"))


def _centered(nodes, styles, build, flush):
    i = len(nodes)-1
    box = nodes[i]
    root = styles[i]
    fields = {"display", "width", "height", "justify-items", "align-items",
              "font-family", "font-size", "background-color", "selected"}
    word = box["text"].strip(reference.SPACE)
    if (i not in (0, 1) or box["parent"] != i-1 or box["tag"] != "div" or "image" in box or
            box.get("has_comment") or not re.fullmatch(r"[a-zA-Z0-9]+", word) or
            root.get("display") != "grid" or root.get("font-family") != "Ahem" or
            root.keys() - fields - ({"aspect-ratio"} if i else reference.BORDER)):
        raise ValueError("unexpected anonymous Ahem item")
    font = {k: v for k, v in root.items() if k in FONT}
    font["line-height"] = font.get("font-size", "16px")  # Ahem ascent/descent are 0.8/0.2 em.
    tree = [*nodes[:i], dict(box, text=""), dict(box, parent=i, attrs={})]
    group = [*styles, font]
    if i:
        outer, parent = nodes[0], styles[0]
        if (outer["tag"] != "div" or outer["parent"] != -1 or "image" in outer or
                outer["text"].strip(reference.SPACE) or parent.keys() - reference.BORDER - {"width", "selected"}
                or root.get("width") != "100%" or "height" in root or "aspect-ratio" not in root
                or len(word)*reference.length(font["line-height"]) > reference.length(parent.get("width", ""))):
            raise ValueError("expected a definite block containing one percentage Grid")
        # This undecorated, margin-free 100% child has a definite inline
        # basis and no block constraint. A single fixed-width cell with
        # start alignment supplies exactly those containing-block inputs.
        # Native Grid resolves both the percentage and the preferred ratio.
        group[0] = parent | {"display": "grid", "grid-template-columns": "100%", "align-items": "start"}
    yield build(tree, group, [0]*4, flush), None


def _images(nodes, styles, build, flush):
    if len(nodes) % 3 != 2:
        raise ValueError("expected matching image panels and spacers")
    for i in range(0, len(nodes), 3):
        parent, child = nodes[i:i+2]
        if (parent["parent"] != -1 or parent["tag"] != "div" or "image" in parent or child["parent"] != i
                or child["tag"] not in ("div", "img") or ("image" in child) != (child["tag"] == "img")
                or any(n["text"].strip(reference.SPACE) for n in (parent, child))
                or styles[i].get("display") != "inline-grid" or styles[i].keys() - reference.BORDER -
                {"display", "grid-template-columns", "grid-template-rows", "selected"}
                or styles[i+1].keys() - reference.BORDER - {"width", "height", "align-self", "justify-self",
                                                           "background-color", "overflow-x", "overflow-y", "selected"}
                or any(styles[i+1].get("overflow-"+a, "clip") != "clip" for a in "xy")):
            raise ValueError("unsupported image panel")
        space = None
        if i+2 < len(nodes):
            spacer, s = nodes[i+2], styles[i+2]
            if (spacer["parent"] != -1 or spacer["tag"] != "div" or "image" in spacer or
                    spacer["text"].strip(reference.SPACE) or s.keys() - {"height", "selected"}):
                raise ValueError("invalid image spacer")
            space = reference.length(s.get("height", ""))
        tree = [parent, dict(child, parent=0)]
        yield build(tree, styles[i:i+2], [0]*4, flush), (space, parent.get("space_before"))


def requests(test, styles, ref, css, name, build, flush, read):
    checks = []
    pairs = zip(read(test, styles, build, flush), read(ref, css, build, flush), strict=True)
    for (row, signature), (target, other) in pairs:
        if signature != other or protocol.request(0, row) == protocol.request(0, target):
            raise ValueError("mismatched content panel flows or indistinguishable requests")
        if read in (_rows, _multicol):
            if not glyph_paint.has_labels(row) or not glyph_paint.has_labels(target):
                raise ValueError("missing native labels")
            row["label_panel"] = True
        row.update(reference_case=target, reference=name, panel_index=len(checks),
                   compare_baseline=read is not _centered)
        checks.append(row)
    if not checks:
        raise ValueError("empty content panel")
    return checks
