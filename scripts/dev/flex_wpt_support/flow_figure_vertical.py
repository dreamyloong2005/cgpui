"""Native vertical line stacks versus independent float and regular-flow controls."""
import re

from .position_style import PALETTE, dimensions, px


def _root(node):
    style = dict(node["style"])
    style.pop("color", None)
    if style["display"] != "flex" or style["writing-mode"] != "vertical-rl":
        raise ValueError("requires a vertical flex panel")
    box, _ = dimensions(style)
    box["style"] += ";display:flex"
    box.update(flex=True, children=[])
    return box


def _floats(node):
    css = node["style"]
    if css.keys() != {"border", "width", "height"}:
        raise ValueError("invalid float wrapper")
    outer, _ = dimensions(css)
    width, height, edge = outer["width"], outer["height"], outer["border_left"]
    x = y = line = 0
    ink = []
    for item in node["children"]:
        s = item["style"]
        if (s["float"] != "left" or s.keys() != {"float", "width", "height", "background"}
                or item["children"] or "text" in item):
            raise ValueError("requires plain left floats")
        w, h = px(s["width"]), px(s["height"])
        if x + w > width:
            x, y, line = 0, y + line, 0
        if w > width or y+h > height:
            raise ValueError("floating control overflow")
        ink.append([x+edge, y+edge, w, h, PALETTE[s["background"]]])
        x += w
        line = max(h, line)
    return [0, 0, width+2*edge, height+2*edge], ink


def rows(test, control):
    source, = test.roots
    ref, = control.roots
    if source["style"]["border"] != ref["style"]["border"]:
        raise ValueError("different row borders")
    outer, expected = _floats(ref)
    box, colors = _root(source), [None]
    for row in source["children"]:
        first, br, last = row["children"]
        s = row["style"]
        if (br["tag"] != "br" or s["line-height"] != "0" or s["float"] != "right" or
                s.keys() != {"float", "line-height", "writing-mode"}):
            raise ValueError("requires a zero-strut vertical item with a forced break")
        # One atomic inline per forced line, with zero line-height. Each
        # contributes its own block extent, without an extra font strut.
        lines = dict(style="writing-mode:" + s["writing-mode"], children=[])
        colors.append(None)
        for item in (first, last):
            css = dict(item["style"])
            if (item["tag"] != "span" or item["children"] or "text" in item or css.pop("line-height") != "0"
                    or css.pop("display") != "inline-block" or
                    css.keys() != {"width", "height", "writing-mode", "background"}):
                raise ValueError("unmodeled atomic line")
            child, paint = dimensions(css)
            lines["children"].append(child)
            colors.append(paint["fill"])
        box["children"].append(lines)
    return dict(boxes=[box], colors=colors, expected=expected, outer=outer)


def digits(test, control):
    error, source = test.roots
    target, = control.roots
    under = error["style"]
    if (under["position"] != "absolute" or under["z-index"] != "-1" or error["children"]
            or under.keys() != {"position", "z-index", "background", "height", "width"}
            or target["style"] != {"color": source["style"]["color"]}):
        raise ValueError("unexpected text or underlay")
    backdrop = [0, 0, px(under["width"]), px(under["height"]), PALETTE[under["background"]]]
    box, labels, expected, colors, y = _root(source), [], [], [None], 0
    reference_labels = []
    for item, ref in zip(source["children"], target["children"], strict=True):
        s = dict(item["style"])
        if (s.pop("float") != "right" or s != ref["style"]
                or item["children"] or ref["children"] or s["writing-mode"] != "vertical-rl"
                or not re.fullmatch("[０-９]+\x00[０-９]+", ref["text"])):
            raise ValueError("different fullwidth labels or writing modes")
        # Compare the identical two-line label surfaces at their native
        # box origins. No font rasterizer or glyph advance is assumed.
        labels.append([item["text"], s.pop("color"), s["writing-mode"]])
        child, paint = dimensions(s)
        box["children"].append(child)
        colors.append(paint["fill"])
        t = ref["style"]
        w, h = px(t["width"]), px(t["height"])
        expected.append([0, y, w, h, PALETTE[t["background"]]])
        reference_labels.append([ref["text"], t["color"], t["writing-mode"], expected[-1]])
        y += h
    return dict(boxes=[box], colors=colors, expected=expected, backdrop=backdrop,
                labels=labels, reference_labels=reference_labels)
