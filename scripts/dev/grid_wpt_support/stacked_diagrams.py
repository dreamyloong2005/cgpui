"""Independent vertically stacked, fully framed block diagrams.

A consecutive series of visible opaque backgrounds or complete borders
makes each grid's used block size observable. Accept only equal extents,
equal margins and paint that cannot overlap another frame. Compare every
pair independently, including those beyond the nominal viewport.
"""
from . import diagram, float_diagrams, item_writing, pixels, protocol, reference


def _roots(nodes):
    return [i for i, node in enumerate(nodes) if node["parent"] == -1]


def matches(nodes, styles):
    roots = _roots(nodes)
    return (len(roots) > 1 and len(nodes) == len(styles) and
            all(styles[i].get("display") == "grid" and not styles[i].get("float") for i in roots))


def _frames(nodes, styles):
    roots = _roots(nodes)
    for start, end in zip(roots, [*roots[1:], len(nodes)], strict=True):
        root = styles[start].copy()
        margin = reference.length(root.pop("margin-bottom", "0px"))
        if (margin < 0 or nodes[start]["tag"] != "div" or
                root.get("position", "static") not in ("static", "relative") or
                root.keys() & {"float", "clear", *reference.SIDES} or
                any(k.startswith("margin-") for k in root)):
            raise ValueError("unsupported stacked frame positioning")
        tree = [nodes[start]]
        for node in nodes[start+1:end]:
            if not start <= node["parent"] < start+len(tree):
                raise ValueError("invalid stacked diagram tree")
            tree.append(dict(node, parent=node["parent"]-start))
        if reference.color(root.get("background-color", "transparent")):
            count = 1
        elif all(reference.length(root.get("border-" + k + "-width", "0px")) > 0
                 for k in reference.SIDES):
            count = 4
        else:
            raise ValueError("missing visible stacked frame")
        yield tree, [root, *styles[start+1:end]], margin, count


def requests(test, styles, ref, ref_styles, name, flush):
    if len(_roots(test)) != len(_roots(ref)) or len(ref) != len(ref_styles):
        raise ValueError("unequal stacked diagram counts")
    results = []
    for a, b in zip(_frames(test, styles), _frames(ref, ref_styles), strict=True):
        if a[2] != b[2]:
            raise ValueError("different stacked diagram margins")
        writing = item_writing.matches(*a[:2], *b[:2])
        result = item_writing.request(*a[:2]) if writing else diagram.request(*a[:2], 0, flush=flush)
        result.update(reference=name, stack_tile=len(results), frame_commands=[a[3], b[3]])
        if b[1][0].get("display") == "grid":
            target = diagram.request(*b[:2], 0, flush=flush)
            if protocol.request(0, result) == protocol.request(0, target):
                raise ValueError("indistinguishable native stacked frames")
            result.update(reference_case=target)
        elif writing:
            result.update(expected_rectangles=item_writing.rectangles(*b[:2]))
        else:
            if any("image" in node for node in b[0]):
                raise ValueError("stacked image reference")
            result.update(expected_rectangles=reference.rectangles(*b[:2]))
        results.append(result)
    return results


def _frame_size(paint, count):
    if len(paint) < count or paint[0][:2] != [0, 0]:
        return None
    w = max(x+dx for x, _, dx, *_ in paint[:count])
    h = max(y+dy for _, y, _, dy, *_ in paint[:count])
    if not w or not h or any(y < 0 or y+dy > h for _, y, _, dy, *_ in paint):
        return None
    return w, h


def compare(case, actual, expected):
    a, b = case["frame_commands"]
    size = _frame_size(expected, b)
    if not size or not float_diagrams.contained(expected):
        return dict(status="unsupported", reason="possible stacked reference overlap")
    if _frame_size(actual, a) != size or not float_diagrams.contained(actual):
        return dict(status="failed", actual=actual, expected_rectangles=expected,
                    error="different stacked frame extents or overflowing paint")
    if actual == expected and any(not float(n*16).is_integer() for r in actual for n in r[:4]):
        # Stronger than pixel equivalence: distinct native queries emitted
        # exactly the same ordered stream, including all fractional edges.
        # Check that the reference isn't white or empty without rounding.
        if not case.get("reference_case") or not _visible(expected):
            return dict(status="unsupported", reason="missing visible native frame")
        return dict(status="passed", comparison="identical native paint commands",
                    actual=actual, expected_rectangles=expected, differing_pixels=0)
    return float_diagrams.compare(actual, expected)


def _visible(paint):
    # Compress each positive-area interval to a single sample in paint order.
    # This proves geometric visibility, not the number of differing pixels.
    xs = sorted({v for x, _, w, *_ in paint for v in (x, x+w)})
    ys = sorted({v for _, y, _, h, *_ in paint for v in (y, y+h)})
    if not (2 <= len(xs) <= 1024 and 2 <= len(ys) <= 1024):
        return False
    ix, iy = {v: i for i, v in enumerate(xs)}, {v: i for i, v in enumerate(ys)}
    cells = [[ix[x], iy[y], ix[x+w]-ix[x], iy[y+h]-iy[y], *ink]
             for x, y, w, h, *ink in paint]
    return pixels.compare([], cells, len(xs)-1, len(ys)-1)["differing_pixels"] > 0
