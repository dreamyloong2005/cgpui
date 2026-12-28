"""Compare native label paint and fills with independently placed float/inline controls."""
from math import isfinite

from .flow_stack_source import COLORS
from .position_style import px
from .reference_alignment_source import geometry
from .reference_labels import defaults
from .geometry_text import text_fields


def _run(node, face, em):
    value = node["text"]
    if node["children"] or not value.isascii() or not value.isalpha():
        raise ValueError("requires unbroken text")
    return dict(text_label=True, **text_fields(dict(text=value), {"font-family": face, "font-size": f"{em}px"}))


def labels(test, target, browser):
    face, em = test.font or defaults(browser)
    boxes, layers, expected, probes = [], [], [], []
    for root, ref in zip(test.roots, target.roots, strict=True):
        s, r = dict(root["style"]), dict(ref["style"])
        if (s["display"] != "flex" or any(s.get(k) != r.get(k) for k in (
                "width", "padding", "background", "margin", "margin-bottom", "border-radius"))):
            raise ValueError("invalid text panel")
        s.pop("border-radius", None)
        box = dict(geometry(s, False), children=[])
        ink = [dict(fill=COLORS[s["background"]])]
        control, slots = [], {}
        for a, b in zip(root["children"], ref["children"], strict=True):
            css = dict(a["style"])
            fill = COLORS[css.pop("background")]
            color = COLORS[css.pop("color", "black")]
            align = css.pop("text-align", "left")
            pos = css.pop("position", None)
            if pos not in (None, "relative") or align not in ("center", "left"):
                raise ValueError("unknown text alignment")
            ink.extend([dict(fill=fill, z=int(css.pop("z-index", 0)), relative=bool(pos)), dict(fill=None)])
            # A single unbreakable word may paint past its item's edge.
            run = dict(_run(a, face, em), style="flex:none", run_ink=color)
            item = dict(geometry(css), flex=True, children=[run])
            if align == "center":
                item["style"] += ";justify-content:center"
            box["children"].append(item)
            t = b["style"]
            if b["children"] or (t.get("float") != "left" and t.get("display") != "inline-block") or t.keys() - {
                    "background", "color", "display", "float", "width", "margin", "margin-right", "position", "text-align"}:
                raise ValueError("unknown inline control")
            control.append(dict(style=t, label=b["text"]))
            if a["text"] in slots:
                raise ValueError("ambiguous stack label probe")
            slots[a["text"]] = len(probes)
            probes.append(dict(measure_text=True, **_run(a, face, em)))
        for item in control:
            item["probe"] = slots.pop(item["label"])
        expected.append(dict(style=r, items=control))
        boxes.append(box)
        layers.append(ink)
    return dict(kind="stack", mode="labels", comparison="native-paint-text-order", boxes=boxes, layers=layers,
                probes=probes, expected=expected)


def _commands(plan, metrics):
    r = plan["style"]
    pad = px(r.get("padding", "0"))
    width = px(r["width"])
    height = max(metrics[n["probe"]][1] for n in plan["items"])
    size = [width+2*pad, height+2*pad]
    commands = [["-", 0, 0, *size, COLORS[r["background"]]]]
    x, groups = pad, []
    for n in plan["items"]:
        s = n["style"]
        w = px(s["width"])
        tw, th = metrics[n["probe"]]
        at = x + ((w-tw)/2 if s.get("text-align") == "center" else 0)
        groups.append((s.get("position") == "relative",
                       [["-", x, pad, w, th, COLORS[s["background"]]],
                        [n["label"], at, pad, tw, th, COLORS[s.get("color", "black")]]]))
        x += w + px(s.get("margin-right", "0"))
    if x != width + pad:
        raise ValueError("wrapped or unfilled reference")
    for _, group in sorted(groups, key=lambda pair: pair[0]):
        commands.extend(group)
    return size, commands


def compare_labels(case, panels, raw):
    metrics = []
    for answer in raw:
        x, y, w, h = map(float, answer.split())
        if x or y or not all(isfinite(v) and v > 0 for v in (w, h)):
            raise ValueError("invalid standalone label")
        metrics.append((w, h))
    goal = [_commands(p, metrics) for p in case["expected"]]
    ok = True
    for (size, commands), (wanted, expected) in zip(panels, goal, strict=True):
        ok &= all(abs(a-b) <= .001 for a, b in zip(size, wanted, strict=True))
        for a, b in zip(commands, expected, strict=True):
            ok &= a[0] == b[0] and a[-1] == b[-1] and all(abs(x-y) <= .001 for x, y in zip(a[1:5], b[1:5]))
    return dict(status="passed" if ok else "failed", actual=panels, control=goal)
