"""Translate labeled flex panels; match reference items by text and presentation."""
from .geometry_text import text_fields
from .position_style import dimensions, edges
from . import label_flow_ink_source as ink

_TEXT = {"font-family", "font-size", "color", "line-height", "text-align"}
_COMMON = _TEXT | {"width", "height", "margin", "margin-left", "margin-right", "margin-top",
                   "margin-bottom", "display", "background", "padding", "padding-left",
                   "background-color", "direction", "writing-mode"}


def _identity(node):
    css, text = node["style"], node.get("text")
    painted = [text, css.get("background", css.get("background-color")), css.get("border")]
    if text:
        painted += [css.get(k) for k in sorted(_TEXT - {"text-align"})]
        painted += [css.get("text-align", "left"), css.get("writing-mode"), css.get("direction", "ltr")]
    return painted


def _metrics(node, face, em):
    s = node["style"]
    text = node.get("text", "")
    return text_fields(dict(text=text, default_family=face), {"font-size": f"{em}px", **s})


def _box(node, child):
    s = node["style"]
    extra = {"flex", "position", "top", "left", "z-index", "list-style-type"} if child else {
        "position", "border", "flex-wrap", "align-content", "flex-direction"}
    if s.keys() - _COMMON - extra:
        raise ValueError("unsupported labeled box style")
    if child and (node["children"] or s.get("display") not in (None, "block", "inline-block")):
        raise ValueError("expected one leaf per flex item")
    if not child and (s.get("display") != "flex" or s.get("position") not in (None, "relative")):
        raise ValueError("expected a labeled Flex root")
    if (node["tag"] == "li") != (s.get("list-style-type") == "none"):
        raise ValueError("list marker")
    skip = _TEXT | {"list-style-type", "z-index", "background", "background-color"}
    box, _ = dimensions({k: v for k, v in s.items() if k not in skip}, child=child)
    if not child:
        box.update(edges(s, "margin"))
    return box


def _roots(doc):
    if len(doc.roots) == 1 and doc.roots[0]["style"] == {"writing-mode": "vertical-lr"}:
        return doc.roots[0]["children"]
    return doc.roots


def _reference(panel, items, probe_ids, width):
    s = panel["style"]
    if s.keys() - _COMMON - {"border", "padding-top", "position", "flex-direction", "float", "clear"}:
        raise ValueError("unknown reference host")
    if (s.get("position") not in (None, "relative") or s.get("flex-direction", "row") != "row"
            or s.get("border") not in (None, "1px solid black")):
        raise ValueError("unsupported reference positioning")
    rows = []
    for i, n in enumerate(panel["children"]):
        t = n["style"]
        if (n["children"] or t.keys() - _COMMON - {"float", "list-style-type"}
                or (n["tag"] == "li") != (t.get("list-style-type") == "none")
                or (t.get("display") == "inline-block" and not t.get("float") and i and n["separator"])):
            raise ValueError("unsupported reference item")
        key = _identity(n)
        # Repeated visually identical items are interchangeable. Keep occurrence order.
        index = next(j for j, a in enumerate(items) if a == key)
        items[index] = None
        row = dict(style=t, index=index)
        if "text" in n and "height" not in t:
            row["probe"] = probe_ids[index]
        rows.append(row)
    return dict(style=s, items=rows, available=width)


def panels(test, target, face, em, *, multiline=False, initial=False):
    hosts, controls = _roots(test), _roots(target)
    if multiline and len(hosts) != 1:
        raise ValueError("expected one multiline subject")
    groups = [controls] if multiline else [[c] for c in controls]
    boxes, probes, plans = [], [], []
    surfaces, paints = [], []
    for host, group in zip(hosts, groups, strict=True):
        s = host["style"]
        if not multiline and (_identity(host) != _identity(group[0])
                              or edges(s, "margin") != edges(group[0]["style"], "margin")):
            raise ValueError("different host appearance")
        box = _box(host, False)
        if not s.get("writing-mode"):
            box["available_width"] = test.available
        box["children"] = []
        keys, back, probe_ids = [], None, {}
        for n in host["children"]:
            child = _box(n, True)
            child.update(_metrics(n, face, em))
            if not initial and "text" in n and "height" not in n["style"]:
                probe_ids[len(keys)] = len(probes)
                probes.append(dict(measure_text=True, **_metrics(n, face, em)))
            if "z-index" in n["style"]:
                if (n["style"]["z-index"] != "-1" or not child.get("absolute") or back
                        or n.get("text") or n is not host["children"][-1]):
                    raise ValueError("unexpected positioned item")
                back = [child["left"], child["top"], child["width"], child["height"]]
            else:
                keys.append(_identity(n))
            box["children"].append(child)
        boxes.append(box)
        if initial:
            continue
        pending = list(keys)
        strips = [_reference(c, pending, probe_ids, target.available) for c in group]
        if any(pending) or not keys:
            raise ValueError("incomplete label correspondence")
        plans.append(dict(strips=strips, identities=keys, back=back))
        surfaces.append(ink.describe(host))
        paints.append([ink.describe(c) for c in group])
    return dict(boxes=boxes + probes, comparison="labelled-flow-border-boxes", expected=plans,
                surface={"label_flow": surfaces}, label_flow_controls=paints)
