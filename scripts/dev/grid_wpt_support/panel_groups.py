"""Paired external flows for adjacent, independently measured Grid diagrams."""
import math

from . import diagram, glyph_paint, panel_content, protocol, reference
from .reftest_header import caption


def _roots(nodes):
    return [i for i, n in enumerate(nodes) if n["parent"] == -1 and n["tag"] != "p"]


def matches(nodes, styles, ref, css):
    if panel_content.reader(nodes, styles):
        return True
    roots = _roots(nodes)
    if not roots:
        return False
    i = roots[0]
    if styles[i].get("display") == "inline-grid":
        return i == 0 and css[0].get("display") == "inline-block" and any(n["tag"] == "br" for n in nodes)
    if (styles[i].get("float") == "left" and "display" not in styles[i] and
            not styles[i].keys() - {"width", "float", "selected"}):
        return any(s.get("display") == "grid" and s.get("position") == "relative" for s in styles)
    return (len(roots) > 1 and i == 0 and nodes[0]["tag"] == "div" and nodes[1]["tag"] == "br" and
            styles[roots[1]].get("display") == "grid" and nodes[0]["text"].strip())


def _tree(nodes, i, stop):
    tree = [dict(nodes[i], parent=-1)]
    for n in nodes[i+1:stop]:
        if n["parent"] != i or n["tag"] != "div" or "image" in n:
            raise ValueError("expected a direct panel leaf")
        tree.append(dict(n, parent=0))
    if (len(tree) < 2 or tree[0]["tag"] != "div" or tree[0]["text"].strip(reference.SPACE)
            or "image" in tree[0]):
        raise ValueError("expected a simple panel frame")
    return tree


def _columns(nodes, styles, first, build):
    i = first
    while i < len(nodes):
        group, parent = styles[i], nodes[i]
        if (group.keys() - {"width", "float", "selected"} or group.get("float") != "left" or
                parent["parent"] != -1 or parent["tag"] != "div" or parent["text"].strip(reference.SPACE)
                or "image" in parent):
            raise ValueError("expected an empty floated panel column")
        width = reference.length(group.get("width", ""))
        heading = None
        j = i+1
        if j < len(nodes) and nodes[j]["tag"] == "h3":
            if (nodes[j]["parent"] != i or styles[j].keys() -
                    {"font-weight", "margin-top", "margin-bottom", "selected"}):
                raise ValueError("unexpected floated heading")
            heading = (styles[j], nodes[j]["text"])
            j += 1
        first_panel = j
        while j < len(nodes) and nodes[j]["parent"] != -1:
            if nodes[j]["parent"] != i:
                raise ValueError("misnested panel grid")
            root = dict(styles[j])
            gap = reference.length(root.pop("margin-bottom", "0px"))
            if (gap < 0 or root.get("display") != "grid" or root.get("position") != "relative" or
                    root.keys() & {"float", "clear", "top", "left", "right", "bottom"} or
                    not 0 < reference.length(root.get("width", "")) <= width):
                raise ValueError("unsupported column panel frame")
            end = j+1
            while end < len(nodes) and nodes[end]["parent"] == j:
                if nodes[end]["text"].strip() and styles[end].get("font-family") != "Ahem":
                    raise ValueError("unsupported column panel text")
                end += 1
            tree = _tree(nodes, j, end)
            request = build(tree, [root, *styles[j+1:end]], [0]*4, False)
            yield request, (j == first_panel, width, gap, heading)
            j = end
        if j == first_panel:
            raise ValueError("empty floated panel column")
        i = j


def _inline(test, styles, ref, css, name, build):
    checks = []
    pending_break = False
    for i, j in zip(_roots(test), _roots(ref), strict=True):
        if test[i]["tag"] == "br":
            if (pending_break or not checks or test[i]["text"] or ref[j]["text"] or
                    ref[j]["tag"] != "br" or styles[i] != css[j] or
                    styles[i] != {"display": "inline", "selected": True}):
                raise ValueError("unmatched inline panel break")
            pending_break = True
            continue
        pending_break = False
        if (test[i].get("space_before") != ref[j].get("space_before") or
                i+1 >= len(test) or styles[i].keys() - {"display", "grid-template-rows",
                    "grid-template-columns", "selected"} or styles[i].get("display") != "inline-grid" or
                styles[i+1].get("display") != "grid" or test[i+1]["text"].strip(reference.SPACE) or
                css[j].keys() != {"display", "width", "height", "background-color", "selected"} or
                css[j]["display"] != "inline-block" or ref[j]["text"].strip(reference.SPACE) or ref[j]["tag"] != "div"):
            raise ValueError("unsupported paired inline block")
        tree = _tree(test, i, i+2)
        row = build(tree, styles[i:i+2], [0]*4, True)
        w, h = (reference.length(css[j][k]) for k in ("width", "height"))
        ink = reference.frame(css[j], 0, 0, w, h, [0]*4)
        # An empty inline-block contributes its bottom margin edge as baseline.
        row.update(reference=name, expected_rectangles=ink, expected_frame=[w, h, h], panel_index=len(checks))
        checks.append(row)
    if (not checks or pending_break or len(_roots(test))+len(checks) != len(test) or len(_roots(ref)) != len(ref)
            or any(n["tag"] == "p" or "image" in n for n in test+ref)):
        raise ValueError("unexpected extra inline panel contents")
    return checks


def _marked(nodes, styles):
    if (not (nodes[0]["tag"] == "div" and nodes[0]["parent"] == -1 and nodes[0]["text"].strip()
            and nodes[1]["tag"] == "br" and nodes[1]["parent"] == 0 and not nodes[1]["text"]
            and styles[:2] == [{"selected": True}, {"display": "inline", "selected": True}])):
        raise ValueError("unsupported two-line caption")
    return nodes[0]["text"], nodes[0].get("offsets")


def _ordered(nodes, styles, reference_side):
    roots = _roots(nodes)[1:]
    if not roots or roots[0] != 2:
        raise ValueError("missing grids after heading")
    for i, end in zip(roots, [*roots[1:], len(nodes)], strict=True):
        root = dict(styles[i])
        tree = _tree(nodes, i, end)
        children = styles[i+1:end]
        if root.get("float") == "left":
            del root["float"]
            w, h = (reference.length(root.get(k, "")) for k in ("width", "height"))
            if root.keys() - {"width", "height", "selected"} - (set() if reference_side else
                    {"grid-template-columns", "grid-template-rows", "display"}) or any(n["text"].strip() for n in tree):
                raise ValueError("expected empty fixed-size floats")
            flow = (w, h)
            if reference_side:
                yield reference.rectangles(tree, [root, *children]), flow
                continue
        else:
            flow = None
            if (root.keys() - {"display", "selected", "background-color", "grid-template-columns",
                               "grid-template-rows", "grid-template-areas"} or
                    any(not n["text"].strip() for n in tree[1:])):
                raise ValueError("expected in-flow label panels")
        row = diagram.request(tree, [root, *children], 0)
        if flow is None and not glyph_paint.has_labels(row):
            raise ValueError("expected visible labels")
        yield row, flow


def requests(test, styles, ref, css, name, build, flush):
    if read := panel_content.reader(test, styles):
        return panel_content.requests(test, styles, ref, css, name, build, flush, read)
    checks = []
    if styles[0].get("display") == "inline-grid":
        return _inline(test, styles, ref, css, name, build)
    if test[1]["tag"] == "br":
        if len(ref) < 2 or _marked(test, styles) != _marked(ref, css):
            raise ValueError("different two-line captions")
        pairs = zip(_ordered(test, styles, False), _ordered(ref, css, True), strict=True)
    else:
        head, start = caption(test, styles)
        target, other = caption(ref, css)
        if head != target:
            raise ValueError("different column captions")
        pairs = zip(_columns(test, styles, start, build), _columns(ref, css, other, build), strict=True)
    for (a, flow), (b, match) in pairs:
        if flow != match:
            raise ValueError("different group contexts")
        if isinstance(b, list):
            a.update(property="grid-panel", expected_rectangles=b, expected_frame=list(flow))
        else:
            if protocol.request(0, a) == protocol.request(0, b):
                raise ValueError("indistinguishable group requests")
            a.update(reference_case=b, compare_baseline=False)
            if flow is None:
                a["property"] = b["property"] = "grid-panel"
                a["label_panel"] = True
        a.update(reference=name, panel_index=len(checks))
        checks.append(a)
    if not checks:
        raise ValueError("empty group of diagrams")
    return checks


def compare_labels(case, value, references):
    """No fractional-origin ambiguity: require identical geometry and glyph streams."""
    if len(references) != 1 or references[0][0] != "ok":
        raise ValueError("missing independent label panel")
    head, stream = value.split(" : ", 1)
    frame = list(map(float, head.split()))
    if len(frame) != 3 or min(frame[:2]) <= 0 or not all(map(math.isfinite, frame)):
        raise ValueError("invalid label panel dimensions")
    if references[0][1] != value:
        raise ValueError("different native label panel commands or geometry")
    _, expected = references[0][1].split(" : ", 1)
    return glyph_paint.compare(case, stream, [("ok", expected)]) | {"frame": frame}
