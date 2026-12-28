"""Compute a two-group baseline control directly from default-face line metrics."""
import math

from . import protocol
from .sampling import _float32

TEST = "alignment/grid-justify-baseline-002.html"
SHA = "e2bdbaf46a2e202b37cab8431af320b3b5df9203a145a38e5402e377a0e12780"
SIZES = (20, 30, 16)


def _metrics():
    # No Grid runs or baseline alignment in this independent measurement.
    rows = [dict(kind="font-line-metrics", to=word, context={"em": em})
            for em in SIZES for word in ("line1", "line2")]
    answers = protocol.run(rows)
    if len(answers) != len(rows):
        return None
    metrics = {}
    for query, (status, value) in zip(rows, answers, strict=True):
        if status != "ok":
            return None
        width, height, baseline = [_float32(float(v)) for v in value.split()]
        if not (0 < width < 200 and 0 < baseline < height < 128):
            return None
        em = query["context"]["em"]
        old, h, b = metrics.get(em, (0, height, baseline))
        if h != height or b != baseline:
            return None
        metrics[em] = (max(old, width), h, b)
    return metrics


def _tree():
    chars = {f"text_char_{i}": ord(ch) for i, ch in enumerate("line1\0line2")}
    children = []
    edges = [0]*8
    for right in (True, False):
        for size in SIZES:
            first = size == SIZES[0]
            rl = first == right
            align = "justify-self:baseline" if first else ""
            css = align + ";writing-mode:vertical-" + ("rl" if rl else "lr")
            item = dict(declarations=css, text_em=size, line_height=size, vertical=True, vertical_rl=rl, **chars)
            if first:
                side = "right" if right else "left"
                item.update({"padding_"+side: 20, "margin_"+side: 20})
            children.append(item)
            edges.extend(item.get(k+"_"+d, 0) for k in ("margin", "padding") for d in ("top", "right", "bottom", "left"))
    return dict(kind="geometry", property="", declarations="display:grid;justify-items:last baseline",
                expected=[], context={"width": 200}, children=children, used_edges=edges)


def rectangles(metrics, central):
    # Each item has two vertical lines. Mixed vertical-rl and vertical-lr
    # keep the same line-under edge (left). In each group the first item
    # supplies its first line and has the largest outer extent on its side.
    def under(em):
        _, height, baseline = metrics[em]
        return em/2 if central else em/2 - (baseline-height/2)
    top, rects = 0, []
    for right in (True, False):
        # Right group: 20 margin, 20 padding, 2x20 lines. First line
        # is the rightmost; for the left group it is the leftmost.
        anchor = 200-20-20-20 if right else 20+20
        common = anchor + under(20)
        for em in SIZES:
            width = em*2
            if em == 20:
                left = 200-20-20-width if right else 20
                width += 20
            else:
                left = common - under(em) - (em if right else 0)
            advance = metrics[em][0]
            rects.extend((left, top, width, advance))
            top += advance
    return [float(format(_float32(v), ".9g")) for v in (0, 0, 200, top, *rects)]


def verify(case):
    tree = _tree()
    if (any(case.get(k) != v for k, v in tree.items()) or case.keys() - tree.keys() -
            {"id", "line", "file", "status", "checks", "check_layout", "actual", "differences", "wpt_messages"}):
        return None
    metrics = _metrics()
    if not metrics or case.get("actual") != rectangles(metrics, False):
        return None
    central = rectangles(metrics, True)[4::4]
    actual = [math.floor(x+.5) for x in case["actual"][4::4]]
    checks, statuses, differences = [], [], []
    for i, (expected, used) in enumerate(zip(central, actual, strict=True)):
        check = dict(index=i+1, key="x", value=expected, attribute="data-offset-x",
                     authored=f"{expected:g}", line=case["line"]+i+1, mode="offset", adjust=0)
        checks.append(check)
        statuses.append("passed" if used == expected else "failed")
        if used != expected:
            differences.append(dict(check, ordinal=i, actual=used))
    if (not differences or case.get("checks") != checks or case.get("check_layout") != statuses
            or case.get("differences") != differences or
            [d["ordinal"] for d in differences] != [i for i, msg in case.get("wpt_messages", []) if msg]):
        return None
    return dict(comparison="all native boxes, edges and checkLayout ordinals from isolated font measurements",
                alphabetic_offsets=actual, central_control=central,
                line_metrics={em: dict(advance=advance, height=height, baseline=b)
                              for em, (advance, height, b) in metrics.items()})
