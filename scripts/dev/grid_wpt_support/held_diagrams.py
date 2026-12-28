"""Grids sized by an external block, with independently floated references."""
from . import diagram, reference


def plain(nodes, styles, i):
    # Static wrappers can supply inherited track names via the inert
    # cascade, but must have no paint, other contents or formatting effects.
    return (i+1 < len(nodes) and nodes[i]["tag"] == "div" and
            not nodes[i]["text"].strip(reference.SPACE) and
            not styles[i].keys() - {"selected", "grid-template-areas"} and
            styles[i+1].get("display") == "grid" and nodes[i+1]["parent"] == i and
            all(node["parent"] > i for node in nodes[i+2:]))


def _roots(nodes):
    return [i for i, n in enumerate(nodes) if n["parent"] == -1 and n["tag"] != "p"]


def matches(nodes, styles):
    roots = _roots(nodes)
    return (len(roots) > 1 and len(nodes) == len(styles) and all(
        i+1 < len(nodes) and "border-bottom-width" in styles[i] and nodes[i+1]["parent"] == i
        and styles[i+1].get("display") == "grid" for i in roots))


def _groups(nodes, styles, first):
    roots = [i for i in range(first, len(nodes)) if nodes[i]["parent"] == -1]
    for i, end in zip(roots, [*roots[1:], len(nodes)], strict=True):
        for j in range(i, end):
            n = nodes[j]
            if n["tag"] != "div" or "image" in n or n["text"].strip(reference.SPACE):
                raise ValueError("expected empty held boxes")
        yield nodes[i:end], styles[i:end], i


def _reference(group, width, height):
    nodes, styles, start = group
    ink, row, bottom, x = [], None, 0, 0
    # A single uninterrupted row may float directly in the holder.
    if len(nodes) > 1 and all(n["parent"] == start for n in nodes[1:]):
        row, y = start, 0
    fields = {"selected", "width", "height", "margin-left", "float", "background-color"}
    for i, (n, s) in enumerate(zip(nodes[1:], styles[1:], strict=True), 1):
        if n["parent"] == start and row != start:
            if (s.keys() - {"selected", "clear", "padding-top"} or
                    s.get("clear") != ("left" if row is not None else None)):
                raise ValueError("expected a clearing reference row")
            y = bottom + reference.length(s.get("padding-top", "0px"))
            x, row = 0, start+i
            continue
        if (n["parent"] != row or s.keys() - fields or s.get("float") != "left" or
                not {"width", "height"} <= s.keys()):
            raise ValueError("expected an absolutely sized float")
        w = reference.length(s["width"])
        h = reference.length(s["height"])
        m = reference.length(s.get("margin-left", "0px"))
        x += m
        if min(w, h, m) < 0 or x+w > width or y+h > height:
            raise ValueError("overlapping held reference")
        ink.extend(reference.frame(s, x, y, w, h, [0]*4))
        x += w
        bottom = max(bottom, y+h)
    if not ink:
        raise ValueError("empty held reference")
    return ink


def requests(test, styles, ref, ref_styles, name, caption):
    heading, i = caption(test, styles)
    other, j = caption(ref, ref_styles)
    tests = list(_groups(test, styles, i))
    refs = list(_groups(ref, ref_styles, j))
    if heading != other or len(tests) != len(refs) or not tests:
        raise ValueError("different held diagram count or caption")
    results = []
    for (nodes, group, start), match in zip(tests, refs, strict=True):
        outer = group[0]
        fields = {"selected", "width", "height", "border-bottom-style",
                  "border-bottom-color", "border-bottom-width"}
        if (outer != match[1][0] or outer.keys() - fields or len(nodes) < 3 or
                group[1].get("display") != "grid" or group[1].get("position") or
                nodes[1]["parent"] != start or
                any(n["parent"] != start+1 for n in nodes[2:])):
            raise ValueError("unsupported held diagram")
        w, h, b = (reference.length(outer.get(k, "0px"))
                   for k in ("width", "height", "border-bottom-width"))
        if min(w, h, b) <= 0:
            raise ValueError("missing fixed frame dimensions")
        frame = reference.frame(outer, 0, 0, w, h+b, [0, 0, b, 0])
        tree = [dict(n, parent=0 if k else -1) for k, n in enumerate(nodes[1:])]
        result = diagram.request(tree, group[1:], 0, parent=outer)
        result.update(held_tile=len(results), reference=name, backdrop=frame,
                      expected_rectangles=frame+_reference(match, w, h))
        results.append(result)
    return results
