"""Pair native resolved tracks with the paint of that same layout.

A sequence of marginless inline grids fits the same lines iff the surrounding
line context, intervening whitespace and used inline sizes agree. Require the
block sizes and baseline offsets as well. Compare even overflowing paint on
two mattes, independently for every frame, not just the visible first line.
"""
import math

from . import diagram, float_diagrams, lanes_diagram, protocol, reference


def _frames(nodes, styles, report=False, *, nested_direction=False):
    if len(styles) != len(nodes) or not nodes:
        raise ValueError("incomplete track diagram")
    end = len(nodes)
    if report and nodes[-1]["attrs"].get("id") == "report":
        # Empty diagnostics block on the successful execution path only.
        n = nodes[-1]
        if (n["tag"] != "div" or n["parent"] != -1 or n["text"] or n["attrs"] != {"id": "report"}
                or styles[-1].keys() - {"font-size", "font-family", "line-height", "white-space", "selected"}):
            raise ValueError("visible track diagnostics")
        end -= 1
    roots = [i for i in range(end) if nodes[i]["parent"] == -1]
    if not roots or roots[0] != 0:
        raise ValueError("no track frame root")
    for i, stop in zip(roots, [*roots[1:], end], strict=True):
        ns, ss = [], [s.copy() for s in styles[i:stop]]
        for j in range(i, stop):
            node, s = nodes[j], styles[j]
            if (node["tag"] not in ("div", "item", "x") or node["text"].strip(reference.SPACE)
                    or "image" in node or s.keys() & {"position", "float", "transform", "z-index"}
                    or "direction" in s and not (nested_direction and j != i and s.get("display") == "grid")
                    or j != i and not i <= node["parent"] < j):
                raise ValueError("expected static track frame with empty leaves")
            ns.append(dict(node, parent=-1 if j == i else node["parent"]-i))
        display = ss[0].get("display")
        vertical = ss[0].pop("vertical-align", "baseline")
        if (ns[0]["tag"] != "div" or display not in ("inline-grid", "inline-grid-lanes", "grid")
                or vertical not in ("baseline", "top") or "writing-mode" in ss[0]
                or len(roots) > 1 and display == "grid"
                or [j for j, n in enumerate(ns) if n["parent"] == 0] != [1]
                or ss[1].get("display") != "grid"
                or not any(ss[1].get("grid-template-"+d, "").startswith("subgrid") for d in ("columns", "rows"))
                or any(k.startswith("margin-") for s in ss[:2] for k in s)):
            raise ValueError("expected one marginless subgrid per track frame")
        if display == "inline-grid-lanes":
            if "writing-mode" in ss[1]:
                raise ValueError("orthogonal lane child baseline")
            row = lanes_diagram.request(ns, ss, 0, True)
        else:
            row = diagram.request(ns, ss, 0, flush=True)
        if len(row["children"]) != 1 or "template" not in row["children"][0]:
            raise ValueError("expected native track frame with one child")
        row["property"] = "track-frame"
        flow = (display != "grid", vertical, ns[0].get("space_before"))
        yield i, row, flow


def requests(test, styles, ref, ref_styles, name, reads, flush):
    if flush is not True or not reads:
        raise ValueError("unexpected document margins or missing track reads")
    pairs = zip(_frames(test, styles, True), _frames(ref, ref_styles), reads, strict=True)
    rows = []
    for (index, row, flow), (_, target, other), read in pairs:
        if flow != other or protocol.request(0, row) == protocol.request(0, target):
            raise ValueError("incompatible flow or indistinguishable track frame requests")
        if (read["index"] not in (index, index+1)
                or read["property"] not in ("grid-template-columns", "grid-template-rows")):
            raise ValueError("track getter outside paired subgrid")
        row["context"].update(read_nested=read["index"] != index, read_rows=read["property"].endswith("rows"))
        target["context"]["read_rows"] = target["context"].get("lane_rows", False)
        row.update(reference=name, reference_case=target, track_read=read, line=read["line"],
                   compare_baseline=flow[0] and flow[1] == "baseline")
        rows.append(row)
    return rows


def _decode(value, baseline):
    geometry, encoded, payload = value.split(":")
    frame = list(map(float, geometry.split()))
    if len(frame) != 3 or not all(map(math.isfinite, frame)) or min(frame[:2]) < 0:
        raise ValueError("invalid native track frame")
    getter = bytes.fromhex(encoded).decode()
    data = list(map(float, payload.split()))
    if not getter or not data or len(data) % 7 or not all(map(math.isfinite, data)):
        raise ValueError("incomplete track frame")
    rects = [data[i:i+7] for i in range(0, len(data), 7)]
    if not float_diagrams.contained(rects):
        raise ValueError("track frame extends outside comparison tile")
    return getter, frame if baseline else frame[:2], rects


def compare(case, value, references):
    if len(references) != 1 or references[0][0] != "ok":
        return dict(status="failed", error=f"bad track diagram reference: {references}")
    try:
        getter, actual, a = _decode(value, case["compare_baseline"])
        _, expected, b = _decode(references[0][1], case["compare_baseline"])
        result = float_diagrams.compare(a, b)
    except ValueError as error:
        return dict(status="failed", error=str(error))
    result.update(resolved_tracks=getter, frame=actual, reference_frame=expected)
    if getter != case["track_read"]["expected"] or actual != expected:
        result.update(status="failed", error="resolved tracks or frame differ")
    return result
