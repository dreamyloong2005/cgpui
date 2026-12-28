"""Flex used auto margins, centered table-cell controls and nested percentage rings."""
import re

from .flow_margins_source import MarginSheet, log
from .geometry_text import text_fields
from .position_style import px
from .reference_alignment_source import geometry
from .reference_labels import defaults
from .reference_source import local_pair
from .sizing_ink_style import describe


def _text(subject, control, em):
    label, = subject["children"]
    table, = control["children"]
    row, = table["children"]
    cell, = row["children"]
    style = dict(subject["style"])
    writing = {k: v for k, v in style.items() if k == "writing-mode"}
    if (style.pop("display") != "flex" or style != control["style"] or style["background"] != "silver" or
            style.keys() - {"width", "height", "background", "writing-mode", "margin-top"} or
            label["tag"] != "p" or label["children"] or label["style"] != dict(writing, margin="auto", **{"font-family": "Ahem"}) or
            [n["tag"] for n in (table, row, cell)] != ["table", "tr", "td"] or
            table["style"] != dict(writing, width="100%", height="100%") or row["style"] != writing or
            cell["style"] != {**writing, "text-align": "center", "font-family": "Ahem"} or
            cell["children"] or cell["text"] != label["text"] or not cell["text"].isalpha()):
        raise ValueError("different table-cell control or Ahem run")
    root = geometry(style, False)
    item = geometry(label["style"])
    item.update(text_fields(label, {"font-size": f"{em}px", **label["style"]}))
    root["children"] = [item]
    width, height = (px(control["style"][k]) for k in ("width", "height"))
    w, h = len(cell["text"])*em, em
    if writing:
        if writing["writing-mode"] != "vertical-rl":
            raise ValueError("unexpected inline direction")
        w, h = h, w
    return root, label, [[0, 0, width, height], [(width-w)/2, (height-h)/2, w, h]]


def _rings(subject, ref):
    root, control = None, []
    origin = [0, 0]
    while True:
        s, r = dict(subject["style"]), dict(ref["style"])
        if (s.pop("display") != "flex" or s.pop("border-radius") != "50%" or r.pop("border-radius") != "50%" or
                s["border"] != r["border"] or not re.fullmatch(r"\d+px solid blue", r["border"]) or
                s.keys() != {"width", "height", "margin", "border"} or s["margin"] != r["margin"] or
                r["margin"] != "auto" or subject.get("text") or ref.get("text") or
                r.keys() - {"width", "height", "margin", "margin-top", "border"}):
            raise ValueError("unexpected concentric ring")
        edge = px(r["border"].split()[0])
        size = [px(r[k])+2*edge for k in ("width", "height")]
        if root is None:
            root = box = geometry(s, False)
        else:
            fields = {}
            for attr in ("width", "height"):
                m = re.fullmatch(r"calc\((\d+)% - (\d+px)\)", s.pop(attr))
                if not m:
                    raise ValueError("expected percentage minus length")
                fields[attr+"_calc_percent"] = int(m[1])
                fields[attr+"_calc_pixels"] = -px(m[2])
            child = dict(geometry(s), flex=True, **fields)
            box["children"] = [child]
            box = child
            x, y, w, h = control[-1]
            origin = [x+(w-size[0])/2, y+parent_edge+px(r["margin-top"])]
        control.append(origin+size)
        if not ref["children"] and not subject["children"]:
            break
        parent_edge = edge
        ref, = ref["children"]
        subject, = subject["children"]
    if len(control) != 3:
        raise ValueError("different ring count")
    return root, control


def read(path, row, browser):
    (ref, _), = row["references"]
    test, target = local_pair(path, row, ref, MarginSheet)
    em = defaults(browser)[1] if browser else 16
    test.resolve(em)
    target.resolve(em)
    first, second, rings = test.roots
    a, b, reference = target.roots
    one, ok, horizontal = _text(first, a, em)
    two, vertical, upright = _text(second, b, em)
    checks, lines = log(test, target, [ok, vertical])
    circles, nested = _rings(rings, reference)
    return dict(kind="flows", name=path.name, comparison="auto-margin-panels", reference=ref,
                boxes=[one, two, circles], checks=checks, expected=[horizontal, upright, nested], lines=lines,
                surface=dict(sizing=describe(test.roots, em=em)), sizing_controls=describe(target.roots, em=em))


def collect(path, row, browser=None):
    if path.name != "auto-margins-001.html" or row["type"] != "reftest":
        return []
    try:
        return [read(path, row, browser)]
    except (ValueError, TypeError, IndexError, KeyError, OSError) as exc:
        return [dict(kind="unsupported", name=path.name, reason=f"auto margins: {exc}")]


def compare(case, results):
    margins, lines = [], []
    # Each host has one unpositioned item and no padding, gap or border:
    # the four distances from its border box are the used auto margins.
    for panel, check in zip(results[:-1], case["checks"], strict=True):
        (_, _, width, height), (x, y, w, h) = panel
        edges = [y, width-x-w, height-y-h, x]
        margins.append(edges)
        lines.append(check["prefix"] + (check["yes"] if all(map(int, edges)) else check["no"]))
    ok = lines == case["lines"] and results == case["expected"]
    return dict(status="passed" if ok else "failed", actual=results, margins=margins, log=lines)
