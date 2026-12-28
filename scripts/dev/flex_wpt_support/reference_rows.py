"""Native spanned flex rows vs explicit reference anchors, inline blocks or floats."""
from math import isfinite

from .position_style import dimensions
from .reference_labels import defaults, label
from .reference_row_controls import frames
from .reference_rows_source import rows
from . import row_formats

_HOST = {"border", "background", "margin", "width", "height", "font-family", "position", "direction"}
_ITEM = {"background", "margin", "margin-top", "padding", "width", "height", "display", "font-family",
         "max-width", "color", "place-items", "align-self", "order", "flex", "flex-grow", "flex-shrink", "flex-basis"}
_FLEX = {"display", "flex-flow", "flex-direction", "flex-wrap", "align-items", "align-content", "justify-content"}


def _visual(node):
    keys = ("background", "border", "font-family", "color", "place-items")
    return (node.get("text"), *[node["style"].get(k) for k in keys])


def _subject(host, browser):
    s = host["style"]
    if s.get("display") != "flex" or s.keys() - _HOST - _FLEX or s.get("position") not in (None, "relative"):
        raise ValueError("unexpected spanned host")
    box, _ = dimensions({k: v for k, v in s.items() if k not in ("font-family", "background")})
    box["children"] = []
    for item in host["children"]:
        t = item["style"]
        if t.keys() - _ITEM or t.get("display") not in (None, "inline-block", "block", "inline-grid"):
            raise ValueError("unsupported labeled item")
        if t.get("display") == "inline-grid" and not {"width", "height"} <= t.keys():
            raise ValueError("intrinsic grid item")
        css = {k: v for k, v in t.items() if k not in ("font-family", "background", "color", "place-items")}
        if s.get("direction") == "rtl":
            css["direction"] = "rtl"
        if css.get("height") == "auto":
            del css["height"]
        child, _ = dimensions(css, child=True)
        child.update(label(item["text"], t, browser))
        box["children"].append(child)
    return box


def _plan(root, keys, probes, browser, clear):
    s = root["style"]
    if (s.keys() - _HOST - {"white-space", "padding", "padding-top", "display", "justify-content", "flex-direction"}
            or s.get("border") not in (None, "1px solid black") or s.get("white-space") not in (None, "nowrap")
            or s.get("display") not in (None, "flex") or s.get("position") not in (None, "relative")):
        raise ValueError("unexpected row control")
    ids = list(map(_visual, root["children"]))
    if len(ids) != len(set(ids)) or sorted(ids) != sorted(keys):
        raise ValueError("ambiguous row identity")
    items = []
    for i, node in enumerate(root["children"]):
        t = dict(node["style"])
        if t.get("float") and not ("height" in s or clear):
            raise ValueError("uncleared reference floats")
        if i and node["separator"] and t.get("display") == "inline-block" and "position" not in t:
            raise ValueError("non-adjacent inline controls")
        if not {"width", "height"} <= t.keys():
            # The probe has no sizing or flex declarations, only a single text
            # run. Layout is independently calculated from the control CSS.
            t["probe"] = len(probes)
            probes.append(dict(measure_text=True, **label(node["text"], t, browser)))
        items.append(t)
    return dict(style=s, items=items, order=[ids.index(k) for k in keys])


def collect(path, row, ref, browser):
    url, = row["urls"]
    prefix = "/css/css-flexbox/flexbox_"
    if (not url.startswith(prefix) or not ref.startswith(prefix) or "/" in ref[len(prefix):]
            or url != "/css/css-flexbox/" + path.name or any(v["metadata"] for v in row["variants"])):
        return []
    try:
        _, em = defaults(browser)
        test, target = rows(path, url, em), rows(path.with_name(ref.rsplit("/", 1)[1]), ref, em)
        if (test.refs != row["references"] or target.refs or test.clear or test.caption != target.caption
                or test.trailing != target.trailing):
            return []
        boxes, probes, plans, identities = [], [], [], []
        for host, other in zip(test.roots, target.roots, strict=True):
            if _visual(host) != _visual(other) or host["style"].get("margin") != other["style"].get("margin"):
                return []
            boxes.append(_subject(host, browser))
            keys = list(map(_visual, host["children"]))
            identities.append(keys)
            plans.append(_plan(other, keys, probes, browser, target.clear))
        fixed = not probes
        source, controls = row_formats.panels(test, target, fixed, em)
        ink = {}
        if source and all(source) and all(controls):
            for panel, plan in zip(controls, plans, strict=True):
                panel["items"] = [panel["items"][i] for i in plan["order"]]
                for item, index in zip(panel["items"], plan["order"], strict=True):
                    if "right" in item:
                        item["probe"] = plan["items"][index]["probe"]
            ink = dict(surface=dict(labels=source), row_controls=controls)
        return [dict(kind="reftest", name=path.name, boxes=boxes + probes, reference=ref, identities=identities,
                     **ink,
                     expected=[frames(plan, []) for plan in plans] if fixed else plans,
                     comparison="fixed-control-border-boxes" if fixed else "intrinsic-label-border-boxes")]
    except (ValueError, TypeError, KeyError):
        return []


def compare(case, results):
    count = len(case["expected"])
    if not count or count >= len(results) or len(results) != len(case["boxes"]):
        raise ValueError("missing native rows or independent text measurements")
    probes = []
    for box, result in zip(case["boxes"][count:], results[count:], strict=True):
        frame, = result
        if not box.get("measure_text") or len(frame) != 4 or not all(map(isfinite, frame)) or min(frame[2:]) <= 0:
            raise ValueError("invalid text-only measurement")
        probes.append(frame)
    expected = [frames(plan, probes) for plan in case["expected"]]
    actual = results[:count]
    delta = max(abs(a - b) for test, ref in zip(actual, expected, strict=True)
                for rect, check in zip(test, ref, strict=True) for a, b in zip(rect, check, strict=True))
    return dict(status="passed" if delta <= 0.0001 else "failed", actual=actual,
                control=expected, probes=probes, max_difference=delta)
