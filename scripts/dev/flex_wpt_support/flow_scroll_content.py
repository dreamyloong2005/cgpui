"""Fixed inline boxes and table row controls using classic forced scrollbars."""
from .flow_scroll_boxes import CLASSIC, metrics, native
from .position_style import px


def _row(control):
    table, = control["children"]
    row, = table["children"]
    if table["tag"] != "table" or row["tag"] != "tr" or table["style"]["padding"] != "0":
        raise ValueError("expected an unpadded table")
    width = px(table["style"]["width"])
    for i, td in enumerate(row["children"]):
        css = td["style"]
        if (td["tag"] != "td" or css["width"] != "50%" or css["padding"] != "0"
                or css["border-spacing"] != "0" or td["children"]):
            raise ValueError("unexpected scroll-control table cell")
        yield width / 2, px(css["height"]), css["background-color"]


def _items(control, w, h):
    for node in control["children"]:
        css = node["style"]
        if node["tag"] == "table":
            yield from _row(control)
            return
        if node["children"] or node["tag"] != "div":
            raise ValueError("expected flat scroll controls")
        if css.get("display") == "inline-block" and css["width"] == "50%":
            yield w / 2, px(css["height"]), css["background-color"]
        elif css["height"] == "100%" and "width" not in css:
            yield w, h, css["background-color"]
        else:
            raise ValueError("unsupported scroll control size")


def collect(test, ref, name):
    boxes, checks, expected = [], [], []
    if test.available != ref.available:
        raise ValueError("different body widths")
    for panel, control in zip(test.roots, ref.roots, strict=True):
        s = control["style"]
        if panel["style"]["overflow"] != "scroll" or s["overflow"] != "scroll":
            raise ValueError("missing forced scrollbars")
        box = native(panel, CLASSIC)
        box["available_width"] = test.available
        pad = px(s.get("padding", "0"))
        w = ref.available - 2 * pad - CLASSIC
        h = px(s["height"]) - CLASSIC if s["height"] != "auto" else None
        items = list(_items(control, w, h))
        x = pad
        frames = []
        for item, (cw, ch, fill) in zip(panel["children"], items, strict=True):
            if item["style"]["background-color"] != fill:
                raise ValueError("different slot colors")
            if "border" in item["style"] and item["style"]["border"] != control["children"][0]["style"]["border"]:
                raise ValueError("different scroll borders")
            frames.append([x, pad, cw, ch])
            x += cw
        if h is None:
            h = max(r[3] for r in frames)
        boxes.append(box)
        expected.append([[0, 0, ref.available, h + CLASSIC + 2*pad], *frames])
        checks.append(metrics(box, 0))
    return [dict(kind="flows", comparison="scroll-fixed-controls", boxes=boxes,
                 scroll_gutters=[CLASSIC]*len(boxes), expected=expected), *checks]
