"""Overlapping items: observe PaintList rather than sorting test items in Python."""
import re

from .flows_source import cascade
from .reference_alignment_source import Alignment, geometry
from .position_style import px
from .reference_paint_planes import COLORS, control, metric
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-(?:items-as-stacking-contexts-00[13]|paint-ordering-00[1-3])\.x?html")


class Panels(Alignment):
    def handle_startendtag(self, tag, attrs):
        if tag == "div" and self.url.endswith(".xhtml"):
            self.handle_starttag(tag, attrs)
            return self.handle_endtag(tag)
        super().handle_startendtag(tag, attrs)

    def resolve(self):
        self.styles = [re.sub(r"body\s*\{\s*line-height:\s*0;\s*\}", "", css) for css in self.styles]
        cascade(self, 16)
        result = []
        for panel in self.roots:
            s = panel["style"]
            if s == {"clear": "both"} and not panel["children"]:
                if result[-1]["style"].get("float") != "left":
                    raise ValueError("unmatched clear")
            elif s.keys() == {"height"} and not panel["children"]:
                prev = result[-1]["style"]
                if prev["position"] != "absolute" or prev["margin-bottom"] != "2px" or s["height"] != "20px":
                    raise ValueError("unknown placeholder")
            else:
                result.append(panel)
        return result


def _native(node, ink, root=False):
    s = node["style"]
    if node.get("text") or node["tag"] != "div":
        raise ValueError("requires solid paint")
    props = {k: v for k, v in s.items() if k != "z-index" and not (k == "position" and v == "relative")}
    ink.append(dict(fill=COLORS[s.get("background", "transparent")], z=int(s.get("z-index", 0)),
                    positioned="position" in s or "z-index" in s, relative=s.get("position") == "relative"))
    box = geometry(props, not root)
    if node["children"]:
        box["children"] = [_native(c, ink) for c in node["children"]]
    return box


def _build(test, target):
    if test.breaks != target.breaks:
        raise ValueError("unmatched panel line breaks")
    boxes, layers, expected = [], [], []
    y = 0
    for subject, other in zip(test.resolve(), target.resolve(), strict=True):
        s, r = subject["style"], other["style"]
        if s["display"] not in ("inline-flex", "flex") or not subject["children"]:
            raise ValueError("missing Flex subject")
        if other["children"] and any(s.get(k) != r.get(k) for k in (
                "margin-right", "margin-bottom", "border", "width", "height", "padding")):
            raise ValueError("inconsistent panel dimensions")
        ink = []
        box = _native(subject, ink, True)
        if "width" not in box:
            box["available_width"] = test.available
        # Stack independent panels in a single comparison surface. Native
        # heights advance the test side; only control sizes advance the goal.
        bottom = px(s.get("margin-bottom", "0"))
        layers.append(dict(index=len(boxes), ink=ink, level=0, offset=[0, 0, 0, bottom],
                           floating=False, absolute=False))
        boxes.append(box)
        expected.extend([a, b+y, w, h, rgb] for a, b, w, h, rgb in control(other))
        y += metric(r)[1] + px(r.get("margin-bottom", "0"))
    return dict(kind="paint", boxes=boxes, comparison="native-paint-list-rgb", layers=layers, expected=expected)


def collect(path, row, ref):
    try:
        case = _build(*local_pair(path, row, ref, Panels))
        return [dict(case, name=path.name, reference=ref)]
    except (ValueError, TypeError, KeyError, IndexError):
        return []
