"""Compare shrink-to-fit wrappers and painted order tests with WPT blank.html."""
import re

from .position_style import PALETTE, px
from .reference_classic_source import Classic, native
from .reference_labels import defaults

TARGET = re.compile(r"flexbox_(?:stf-(?:abspos|fixpos|float|inline-block|table(?:-caption|-cell|-row-group|-row)?)|"
                    r"order-noninteger-invalid|width-overflow)\.html")
_ROLE = {"table": 1, "table-cell": 2, "table-caption": 3, "table-row": 5, "table-row-group": 6}


def _blank(path, row, ref, em):
    if (ref != "/css/reference/blank.html" or row["urls"] != ["/css/css-flexbox/" + path.name]
            or any(v["metadata"] for v in row["variants"])):
        raise ValueError("expected a static blank.html reference")
    text = (path.parent.parent / "reference/blank.html").read_text(encoding="utf8")
    if not re.fullmatch(r"\s*<!doctype html>\s*<title>[^<>]*</title>\s*",
                        re.sub(r"<!--.*?-->", "", text, flags=re.S), re.I):
        raise ValueError("nonempty control")
    doc = Classic(path, row["urls"][0])
    if doc.caption or doc.refs != row["references"]:
        raise ValueError("unmatched blank control")
    doc.resolve(em)
    return doc


def _paint(box, ink):
    layer = dict(index=0, ink=ink, level=0, offset=[0]*4, floating=False, absolute=False)
    return dict(kind="paint", comparison="native-paint-list-rgb", boxes=[box], layers=[layer], expected=[])


def _order(doc, face, em):
    host, cover = doc.roots
    h = cover["style"]
    if (h.get("position") != "absolute" or cover.get("text") or cover["children"] or
            host["style"].get("display") != "flex" or host["style"].get("margin") != "0" or
            any(node["children"] or node.get("text") for node in host["children"])):
        raise ValueError("unsupported overlay")
    box = native(host, face, em, root=True)
    labels = [dict(fill=None)] + [dict(fill=PALETTE[c["style"]["background"]]) for c in host["children"]]
    rect = [px(h[k]) for k in ("left", "top", "width", "height")]
    case = _paint(box, labels)
    case["layers"].append(dict(fixed=rect, ink=[dict(fill=PALETTE[h["background"]], edges={})],
                               level=1, offset=[0]*4, floating=False, absolute=True))
    # Independent overlays share the viewport origin; the first layer does not advance the second.
    case["layers"][0]["absolute"] = True
    return case


def _shrink(host, face, em):
    s = host["style"]
    wrapper = dict(block_host=True)
    if s.get("display") in _ROLE:
        wrapper["table_role"] = _ROLE[s["display"]]
    elif not (s.get("position") in ("absolute", "fixed") or s.get("float") == "left" or
              s.get("display") == "inline-block"):
        raise ValueError("not shrink-to-fit")
    child, = host["children"]
    style = child["style"]
    if (s.get("background") != "red" or s.keys() - {"background", "position", "display", "float"} or
            style.keys() != {"width", "display", "flex-wrap", "background"} or style["display"] != "flex"
            or style["flex-wrap"] != "wrap" or style["background"] != "white" or not child["children"]):
        raise ValueError("unknown shrink-to-fit diagram")
    for n in child["children"]:
        css = n["style"]
        if css.keys() != {"margin", "width", "color"} or css["color"] != "white" or not n.get("text"):
            raise ValueError("unsupported contrast")
    wrapper["children"] = [native(child, face, em)]
    ink = [dict(fill=PALETTE[s["background"]]), dict(fill=PALETTE[style["background"]])]
    return _paint(wrapper, ink + [dict(fill=None) for _ in child["children"]])


def _clip(root, face, em):
    if root["style"]["background"] != "red" or not root["children"]:
        raise ValueError("missing visible content")
    for item in root["children"]:
        if item["children"] or not item.get("text") or item["style"].keys() - {"width", "margin-top", "margin-bottom"}:
            raise ValueError("unexpected overflow content")
    # A black fill over each text box detects leaking descendants even though
    # the native PaintList harness only exports solid rects, not text glyphs.
    ink = [dict(fill=PALETTE["red"], clip=True)] + [dict(fill=0) for _ in root["children"]]
    return _paint(native(root, face, em, root=True), ink)


def collect(path, row, ref, browser):
    try:
        face, em = defaults(browser)
        doc = _blank(path, row, ref, em)
        if len(doc.roots) == 2:
            case = _order(doc, face, em)
        else:
            root, = doc.roots
            css = root["style"]
            if css.get("overflow") == "hidden" and css.get("width") == "0" and css.get("display") == "flex":
                case = _clip(root, face, em)
            else:
                case = _shrink(root, face, em)
        return [dict(case, name=path.name, reference=ref)]
    except (ValueError, KeyError, TypeError, IndexError):
        return []
