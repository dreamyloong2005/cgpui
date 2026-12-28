"""Orthogonal text runs in ordinary subgrids sharing a lane axis."""

from . import boxes, glyph_paint, protocol, reference, subgrid_orthogonal


def _breaks(tree, css):
    # HTML br represents a forced break, including inside the anonymous
    # text item of a Grid. It doesn't start a new first formatted line.
    nodes, styles = [], []
    parents = {-1: -1}
    inherit = reference.TEXT-{"display"} | {"writing-mode", "direction", "text-indent"}
    for i, (node, style) in enumerate(zip(tree, css, strict=True)):
        parent = node["parent"]
        if parent not in parents:
            raise ValueError("nested content inside a hard break")
        if node["tag"] != "br":
            parents[i] = len(nodes)
            nodes.append(dict(node, parent=parents[parent]))
            styles.append(style.copy())
            continue
        host = nodes[-1]
        inherited = {k: v for k, v in styles[-1].items() if k in inherit}
        text = host["text"]
        if (parent != i-1 or parent < 0 or node["attrs"] or node["text"] or
                host.get("offsets") != [text.find("\0")] or text.count("\0") != 1 or
                not all(run.strip() for run in text.split("\0"))):
            raise ValueError("unexpected orthogonal hard break")
        del host["offsets"]
        if styles[-1].get("display") == "grid":
            if i != len(tree)-1 or style != inherited:
                raise ValueError("unexpected blockified orthogonal break")
        elif style != inherited | {"display": "inline"} or style.get("font-family") != "Ahem":
            raise ValueError("unexpected inline orthogonal break")
    return nodes, styles


def _panel(tree, css, flush, lanes):
    if css[0].get("display") != ("grid-lanes" if lanes else "grid"):
        raise ValueError("expected block-level orthogonal panels")
    nodes, styles = _breaks(tree, css)
    styles[0] = styles[0] | {"display": "grid"}
    row = subgrid_orthogonal._panel(nodes, styles, flush)
    if lanes:
        row["declarations"] = boxes.template(css[0])
        row["context"].update(lane_tree=True, grid_profile=1)
    return row


def requests(test, target, ref, flush):
    rows = []
    for a, b in zip(test, target, strict=True):
        row = _panel(*a, flush, True)
        other = _panel(*b, flush, False)
        if glyph_paint.has_labels(row) != glyph_paint.has_labels(other) or protocol.request(0, row) == protocol.request(0, other):
            raise ValueError("incomplete orthogonal lane controls")
        rows.append(row | dict(reference=ref, reference_case=other, panel_index=len(rows)))
    if not rows:
        raise ValueError("empty orthogonal lane sheet")
    if any(map(glyph_paint.has_labels, rows)):
        row = subgrid_orthogonal._labels(rows)
        row["context"]["grid_profile"] = 1
        other = subgrid_orthogonal._labels([r["reference_case"] for r in rows])
        return [row | dict(reference=ref, reference_case=other)]
    return rows
