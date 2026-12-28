"""Automatic item minima vs independently dimensioned block and float references."""
import re

from .flows_source import Panel, cascade
from .position_style import px
from .reference_alignment_source import geometry
from .reference_min_resources import Resources, aspect, percentage
from .reference_source import local_pair
from .replaced_styles import minimum_item

TARGET = re.compile(r"flexbox-(?:min-(?:height-auto-001|width-auto-00[13456])|"
                    r"flex-direction-column-percentage-ignored)\.html")


def _box(host, child, leaf):
    s, css, inside = host["style"], dict(child["style"]), leaf["style"]
    vertical = s.get("flex-direction") == "column"
    main = "height" if vertical else "width"
    if (s["display"] != "flex" or s.keys() - {"display", "flex-direction", main, "float",
                                              "margin-right", "margin-bottom"}
            or s.get("float") != ("left" if vertical else None) or leaf["children"] or leaf.get("text")
            or css.keys() - {"border", main, "max-" + main, "flex-basis", "overflow-x", "overflow-y"}
            or inside.keys() != {"width", "height", "background"}):
        raise ValueError("unmodeled minimum-size subject")
    # This simple percentage expression has a definite, undecorated containing
    # block. Preserve its fractional result; only the final raster snaps edges.
    calc = re.fullmatch(r"calc\((\d+)% \+ (\d+px)\)", css.get(main, ""))
    if calc:
        css.pop(main)
    overflow = [css.pop(k) for k in ("overflow-x", "overflow-y") if k in css]
    box = geometry(css)
    if calc:
        box[main] = px(s[main]) * int(calc[1]) / 100 + px(calc[2])
    if overflow:
        mode, = overflow
        if mode not in ("auto", "scroll", "hidden", "visible"):
            raise ValueError("unexpected overflow")
        # A non-visible scroll mode computes the opposite visible axis to auto.
        box.update(scrollable_x=mode != "visible", scrollable_y=mode != "visible")
    box["children"] = [geometry(inside)]
    return dict(geometry(s, False), shrink_to_fit=vertical, children=[box])


def _control(host, child, leaf, control):
    nested, = control["children"]
    s, css, inside = host["style"], control["style"], nested["style"]
    main = "height" if css.get("float") == "left" else "width"
    if (nested["children"] or nested.get("text") or inside != leaf["style"] or
            css.keys() - {main, "border", "float", "margin-right", "margin-bottom", "overflow-x", "overflow-y"}
            or any(css.get(k) != child["style"].get(k) for k in ("border", "overflow-x", "overflow-y"))
            or any(css.get(k) != s.get(k) for k in ("float", "margin-right", "margin-bottom"))):
        raise ValueError("different reference content or flow")
    edge = px(css["border"].split()[0])
    w, h = px(inside["width"]), px(inside["height"])
    width = px(css["width"]) + 2 * edge if main == "width" else w + 2 * edge
    height = px(css["height"]) + 2 * edge if main == "height" else h + 2 * edge
    root = [0, 0, px(s["width"]) if main == "width" else width,
            px(s["height"]) if main == "height" else height]
    return [root, [0, 0, width, height], [edge, edge, w, h]]


def collect(path, row, ref, browser):
    try:
        external = "/reference/" in ref
        test, control = local_pair(path, row, ref, Resources if external else Panel,
                                   folder="reference" if external else None)
        for doc in test, control:
            if doc.scripts or doc.headings or doc.caption != test.caption:
                raise ValueError("unexpected diagram content")
            cascade(doc, 16)
        if external:
            if test.breaks != control.breaks:
                raise ValueError("different reference breaks")
            if "percentage-ignored" in path.name:
                return percentage(test, control, path.name, ref, browser)
            return aspect(test, control, path.name, ref)
        boxes, expected, sources, controls = [], [], [], []
        for host, target in zip(test.roots, control.roots, strict=True):
            item, = host["children"]
            child, = item["children"]
            boxes.append(_box(host, item, child))
            expected.append(_control(host, item, child, target))
            sources.append(minimum_item(item))
            controls.append(minimum_item(target))
        return [dict(kind="reftest", name=path.name, reference=ref, comparison="snapped-item-edges",
                     boxes=boxes, expected=expected, surface=dict(replaced=sources), replaced_controls=controls)]
    except (ValueError, TypeError, KeyError, IndexError):
        return []
