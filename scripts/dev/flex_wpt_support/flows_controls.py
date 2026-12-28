"""Fixed floats, compact inline labels and blocks with collapsing vertical margins."""
from .position_style import edges, px


def _place(strip, probes):
    s = strip["style"]
    pad = list(edges(s, "padding").values())
    mt, mr, mb, ml = edges(s, "margin").values()
    edge = int("border" in s)
    top, right, bottom, left = (v + edge for v in pad)
    width = strip["available"] - left - right - ml - mr
    if "width" in s:
        v = s["width"]
        width = width * float(v[:-1]) / 100 if v.endswith("%") else px(v)
    vertical = s.get("writing-mode") == "vertical-lr"
    if vertical and s.get("display") != "flex" or s.get("direction", "ltr") != "ltr":
        raise ValueError("expected an ordinary sequence of fixed items")
    floating = s.get("float") == "left"
    x = y = previous = depth = 0
    kind, placed = None, []
    for row in strip["items"]:
        t = row["style"]
        mt, mr, mb, ml = edges(t, "margin").values()
        h = probes[row["probe"]][3] if "probe" in row else px(t["height"])
        w = px(t["width"]) if "width" in t else width - ml - mr
        mode = "float" if t.get("float") == "left" else t.get("display", "block")
        if kind and mode != kind or min(w, h) <= 0 or min(mt, mr, mb, ml) < 0:
            raise ValueError("mixed, overlapping or empty control items")
        kind = mode
        if vertical or mode == "block":
            if not vertical and not floating and not (top and bottom):
                raise ValueError("uncontained collapsed margin")
            y += max(mt, previous)
            placed.append([row["index"], left + ml, top + y, w, h])
            y += h
            previous = mb
        elif mode in ("float", "inline-block"):
            advance, outer = w + ml + mr, h + mt + mb
            if x + advance > width:
                if mode != "float" or not x or advance > width:
                    raise ValueError("reference needs nontrivial line breaking")
                y, x, depth = y + depth, 0, 0
            if depth and outer != depth:
                raise ValueError("uneven control row")
            placed.append([row["index"], left + x + ml, top + y + mt, w, h])
            x, depth = x + advance, outer
        else:
            raise ValueError("unmodeled reference row")
    if s.get("text-align") == "right":
        if kind != "inline-block" or y:
            raise ValueError("unexpected text alignment")
        for r in placed:
            r[1] += width - x
    h = px(s["height"]) if "height" in s else y + depth + previous
    return width + left + right, h + top + bottom, placed


def expected(plan, probes):
    strips = plan["strips"]
    result = [None] * len(plan["identities"])
    x = y = width = height = 0
    for strip in strips:
        if not strip["items"]:
            if strip["style"].get("clear") != "both":
                raise ValueError("non-clearing empty strip")
            y, x = height, 0
            continue
        w, h, items = _place(strip, probes)
        for index, left, top, wi, hi in items:
            result[index] = [x + left, y + top, wi, hi]
        width = max(width, x + w)
        height = max(height, y + h)
        if strip["style"].get("float") == "left":
            x += w
        elif len(strips) > 1 and not all(r["style"].get("float") == "left" for r in strip["items"]):
            raise ValueError("non-floating multiline control")
    if plan["back"]:
        if plan["back"] not in result or any(k[1] is None for k in plan["identities"]):
            raise ValueError("positioned error indicator not covered")
        result.append(plan["back"])
    return [[0, 0, width, height], *result]


def compare(case, results):
    count = len(case["expected"])
    probes = []
    for group in results[count:]:
        frame, = group
        if min(frame[2:]) <= 0:
            raise ValueError("invalid intrinsic text dimensions")
        probes.append(frame)
    actual = results[:count]
    target = [expected(plan, probes) for plan in case["expected"]]
    error = max(abs(a - b) for host, control in zip(actual, target, strict=True)
                for rect, goal in zip(host, control, strict=True) for a, b in zip(rect, goal, strict=True))
    return dict(status="passed" if error <= .001 else "failed", actual=actual,
                control=target, probes=probes, max_difference=error)
