"""Flex in spanning table cells vs. an independent empty-block reference."""
from grid_wpt_support import cascade
from . import flow_table_spans_input as inputs
from .reference_pixels import compare_ink
from .square_raster import draw


def control_ink(box, items):
    # Fixed table with a first cell spanning every row. The other cells
    # determine row heights, and their sole auto-width child fills the track.
    table, = box["children"]
    rows = table["children"]
    if not table.get("table_fixed") or len(rows) < 2:
        raise ValueError("expected fixed multirow control")
    spanning, _ = rows[0]["children"]
    if spanning["rowspan"] != len(rows) or "width" in spanning:
        raise ValueError("unexpected leading span")
    heights = []
    for i, row in enumerate(rows):
        cell, = row["children"][1 if not i else 0:]
        if cell["rowspan"] != 1 or "width" in cell:
            raise ValueError("unequal fixed tracks or extra span")
        heights.append(cell["children"][0]["height"])
    width, height = table["width"], sum(heights)
    half, child = width / 2, spanning["children"][0]["height"]
    if child > height:
        raise ValueError("reference requires distributing a span deficit")
    frames = [[0, 0, box["width"], height], [0, 0, width, height]]
    y = 0
    for i, h in enumerate(heights):
        frames.append([0, y, width, h])
        if not i:
            frames.extend([[0, 0, half, height], [0, (height-child)/2, half, child]])
        frames.extend([[half, y, half, h]] * 2)
        y += h
    return draw(frames, items, 0, 0)


def collect(path, row, browser):
    (ref, relation), = row["references"]
    if (ref != "/css/css-flexbox/flexbox_rowspan-ref.html" or relation != "==" or
            any(v["metadata"] for v in row["variants"])):
        raise ValueError("unexpected spanning table reference")
    test = inputs.document(path, row["references"])
    control = inputs.document(path.parents[2] / ref.lstrip("/"), [])
    subject_css, control_css = cascade.computed_styles([test, control], browser)
    box, ink = inputs.panel(test, subject_css, control=False)
    box["children"][0]["table_spans"] = True
    reference = control_ink(*inputs.panel(control, control_css, control=True))
    return [dict(kind="flows", comparison="table-control-rgb", name=path.name, reference=ref,
                 boxes=[box], spanning=ink, expected=reference, surface=dict(table=[]))]


def compare(case, results):
    frames, = results
    items = case["spanning"]
    ink = draw(frames, items, 0, 0)
    labels = []
    for i, item in enumerate(items):
        if "label" not in item:
            continue
        x, y, w, h = frames[i]
        if min(w, h) <= 0:
            raise ValueError("missing native flex item")
        labels.append(frames[i])
        if item["label"]["text"] == "\xa0":
            continue
        # A single unbroken word contributes intrinsic width. It paints no
        # contrast only when the entire visible line is on its own color.
        p = item["parent"]
        l, t, width, height = frames[p]
        cx, _, cw, _ = frames[items[p]["parent"]]
        if (item["label"]["color"] != items[p]["fill"] or not l <= cx <= cx+cw <= l+width or
                not t <= y <= y+h <= t+height):
            raise ValueError("potentially visible cell text")
    if not labels:
        raise ValueError("missing native flex text")
    return dict(compare_ink(case, ink), item_bounds=labels)
