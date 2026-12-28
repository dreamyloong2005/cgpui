"""Rows of Grid percentage-size panels with a single empty block contribution."""
from . import boxes, protocol, reference

FONT = {"selected", "font-size", "font-family", "line-height"}
METRICS = FONT | {"writing-mode", "direction"}
SIZES = {p+k for p in ("", "min-", "max-") for k in ("width", "height")}
PLACEMENT = {"grid-"+axis+"-"+end for axis in ("column", "row") for end in ("start", "end")}
EDGE = {"margin-"+side for side in reference.SIDES}
FIELDS = FONT | EDGE | boxes.GRID | reference.BORDER | {"width", "height", "background-color"}


def matches(nodes, styles):
    return (len(nodes) >= 4 and nodes[0]["parent"] == -1 and not styles[0].keys() - FONT and
            nodes[1]["parent"] == 0 and styles[1].get("display") == "inline-grid" and
            nodes[2]["parent"] == 1 and nodes[3]["parent"] == 2 and
            any(k in s and "%" in s[k] for s in styles for k in SIZES))


def _panel(nodes, styles, flush, build):
    top, item, leaf = [dict(s) for s in styles]
    if (any(n["tag"] != "div" or n["text"].strip(reference.SPACE) or "image" in n for n in nodes)
            or top.keys() - FIELDS or top.get("display") != "inline-grid" or
            item.keys() - METRICS - SIZES - PLACEMENT - {"background-color"} or
            leaf.keys() - METRICS - {"width", "height"} or
            any(leaf.get(k) != item.get(k) for k in ("direction", "writing-mode")) or
            any(top.get(k, "normal") not in ("normal", "start") for k in ("justify-items", "align-items"))):
        raise ValueError("expected one fixed transparent block inside a plain Grid item")
    margins = [reference.length(top.pop("margin-"+d, "0px")) for d in reference.SIDES]
    sizes = [reference.length(leaf.get(axis, "")) for axis in ("width", "height")]
    if min(sizes) <= 0 or min(margins) < 0:
        raise ValueError("invalid inline panel block dimensions")
    mode = item.get("writing-mode")
    if mode not in (None, "vertical-lr", "vertical-rl", "sideways-lr"):
        raise ValueError("unsupported panel writing mode")
    if mode:
        sizes.reverse()
    if mode == "sideways-lr":
        # The physical block progression matches vertical-lr and inline
        # progression is reversed. No text, inline line boxes or font
        # baselines exist in this empty fixed-size block.
        item["writing-mode"] = "vertical-lr"
        item["direction"] = "ltr" if item.get("direction") == "rtl" else "rtl"
    tree = [dict(nodes[0], parent=-1), dict(nodes[1], parent=0)]
    request = build(tree, [top, item], margins, flush)
    child, = request["children"]
    # A single child with no ink and no margins contributes exactly
    # these independent sizes. Native Grid still sees the item's own
    # authored percentages, max/min constraints and orthogonal axes.
    child.update(min_content=sizes[0], max_content=sizes[0], line_height=sizes[1], vertical=bool(mode))
    return request, margins


def _panels(nodes, styles, flush, build):
    if len(nodes) != len(styles) or len(nodes) > 1024:
        raise ValueError("invalid inline panel tree")
    i = 0
    while i < len(nodes):
        outer = nodes[i]
        if (outer["parent"] != -1 or outer["tag"] != "div" or outer["text"].strip(reference.SPACE)
                or "image" in outer or outer.get("has_comment") or styles[i].keys() - FONT):
            raise ValueError("unsupported inline panel wrapper")
        gaps = [0, *outer.get("offsets", ()), len(outer["text"])]
        if len(gaps) < 3 or sorted(gaps) != gaps:
            raise ValueError("missing inline panel offsets")
        # Require the same wrapper strut, row breaks and inter-box spaces.
        signature = (styles[i], tuple(a != b for a, b in zip(gaps, gaps[1:])))
        j = i+1
        for k in range(len(gaps)-2):
            if [n["parent"] for n in nodes[j:j+3]] != [i, j, j+1]:
                raise ValueError("invalid inline panel hierarchy")
            request, margins = _panel(nodes[j:j+3], styles[j:j+3], flush, build)
            yield request, (signature, k, margins)
            j += 3
        i = j


def requests(test, styles, ref, css, name, flush, build):
    checks = []
    for (a, line), (b, other) in zip(_panels(test, styles, flush, build), _panels(ref, css, flush, build),
                                     strict=True):
        if line != other or protocol.request(0, a) == protocol.request(0, b):
            raise ValueError("mismatched inline contexts or indistinguishable panels")
        a.update(reference_case=b, reference=name, panel_index=len(checks), panel_margins=line[-1],
                 compare_baseline=True, inline=True)
        checks.append(a)
    if not checks:
        raise ValueError("missing inline Grid panels")
    return checks
