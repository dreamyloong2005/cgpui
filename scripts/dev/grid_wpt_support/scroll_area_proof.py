"""Grid §10.1 single-auto end vs. the unextended container padding box."""
from hashlib import sha256
import re

from . import protocol

IMPLICIT = "abspos/grid-positioned-items-within-grid-implicit-track-001.html"
REPEAT = "grid-definition/grid-auto-repeat-intrinsic-001.html"
PIN = {IMPLICIT: "b1703f7a03b79432c1a8689a83f1089da25cc8f085ca243720a198f20f2447d5",
       REPEAT: "e6b83286b5f1cf4a46de70cd0dec292eff88d3bd24639570ca812a9ff13eb7c1"}
ATTRS = {"data-offset-x": ("x", "offsetLeft"), "data-offset-y": ("y", "offsetTop"),
         "data-expected-width": ("width", "width"), "data-expected-height": ("height", "height")}


def _implicit(rtl, start, width):
    # The explicit grid has three lines. -5 and 5 extend it by two
    # implicit tracks on EACH side. Only the inline axis overflows.
    x = [100, 100, 200, 300, 100, 100]
    y = [50, 50, 150, 250, 50, 50]
    p = 15
    css = ("display:grid;grid-template-columns:200px 300px;grid-template-rows:150px 250px;"
           "grid-auto-columns:100px;grid-auto-rows:50px" + (";direction:rtl" if rtl else ""))
    context = dict(padding_left=p, padding_top=p, padding_right=p, padding_bottom=p, width=width, height=600)
    children = [dict(declarations="grid-column-start:-5;grid-column-end:5;grid-row-start:-5;grid-row-end:5"),
                dict(declarations=f"grid-column-start:{start};grid-row-start:{start}",
                     absolute=True, left=0, top=0, width_percent=100, height_percent=100)]
    host, h = width + 2*p, 600 + 2*p
    reach = max(width, sum(x)) + 2*p
    a, b = p + sum(x[:start+1]), p + sum(y[:start+1])
    boxes = [0, 0, host, h, width+p-sum(x) if rtl else p, p, sum(x), sum(y)]

    def absolute(end):
        return [host-end if rtl else a, b, end-a, h-b]

    return (dict(context=context, declarations=css, children=children), x, y,
            boxes+absolute(reach), boxes+absolute(host), [reach, h])


def _repeat(mode, width):
    # Under a min-content constraint the repetition is initially one.
    # Both minima are fixed and the area is occupied. Sizing the repeat
    # again at that width still gives one repetition, hence three lines.
    x, y = [10, 60], [20]
    host, h = sum(x), 10+sum(y)
    reach = max(host, width)
    css = (f"display:grid;grid-template-columns:repeat({mode}, 10px) minmax(60px, auto);"
           "justify-items:start;inline-size:min-content")
    children = [dict(declarations="grid-column-start:1;grid-column-end:-1", width=width, height=20)]
    boxes = [0, 0, host, h, 0, 10, width, sum(y)]
    legacy = boxes.copy()
    for i in range(4):
        children.append(dict(declarations=f"grid-column-start:{i+1};grid-column-end:{i+2}",
                             absolute=True, width_percent=100, height=5))
        # Line 4 doesn't exist. Thus 3/4 uses a scrolling end, but 4/5
        # has both edges auto and uses the ordinary padding box.
        start = sum(x[:i]) if i <= len(x) else 0
        end = sum(x[:i+1]) if i < len(x) else host
        boxes.extend([start, 0, (reach if i == len(x) else end)-start, 5])
        legacy.extend([start, 0, end-start, 5])
    return dict(context=dict(padding_top=10), declarations=css, children=children), x, y, boxes, legacy, [reach, h]


def _edges(query):
    ctx = query["context"]
    return [0]*4 + [ctx.get("padding_"+s, 0) for s in ("top", "right", "bottom", "left")] + [0]*8*len(query["children"])


def _assertions(lines, rows, boxes, legacy, border):
    checks, differences, replay, messages = [], [], [], []
    for index, line in rows:
        # Some start tags put data attributes on a continuation line.
        tag = " ".join(lines[line-1:line+1]).split(">", 1)[0]
        attrs = re.findall(r'(data-[\w-]+)="(-?\d+)"', tag)
        for attr, text in attrs:
            key, label = ATTRS[attr]
            adjust = border*2 if index == 0 else 0
            offset = 4*index + ("x", "y", "width", "height").index(key)
            if int(text) != legacy[offset]+adjust:
                raise ValueError("assertion not explained by unextended padding box")
            check = dict(index=index, key=key, value=int(text), attribute=attr, authored=text,
                         line=line, mode="offset", adjust=adjust)
            n = len(checks)
            got = boxes[offset]+adjust
            checks.append(check)
            replay.append("passed" if got == int(text) else "failed")
            if replay[-1] == "failed":
                differences.append(check | dict(ordinal=n, actual=got))
                messages.append([n, f'assert_equals: \n<div class="native" {attr}="{text}"></div>\n'
                                    f'{label} expected {text} but got {got}'])
    return dict(checks=checks, differences=differences, check_layout=replay, wpt_messages=messages)


def panels(name, source):
    if sha256(source).hexdigest() != PIN[name]:
        return
    lines = source.decode().splitlines()
    for i, line in enumerate(lines, 1):
        if name == IMPLICIT:
            if not line.startswith('<div class="grid'):
                continue
            start = re.search(r'grid-column: ([23]) / auto;', lines[i+3])
            if not start:
                continue
            args = ("directionRTL" in line, int(start[1]))
            model = _implicit(*args, 800)
            control = _implicit(*args, 900)
            rows, border = [(1, i+1), (2, i+4)], 0
        else:
            group = re.search(r'class="grid gridAuto(Fill|Fit)Auto paddingTop min-content"', line)
            if not group:
                continue
            mode = "auto-"+group[1].lower()
            model = _repeat(mode, 100)
            control = _repeat(mode, 70)
            rows, border = [(j, i+j) for j in range(6)], 2
        query, x, y, boxes, legacy, scroll = model
        assertions = _assertions(lines, rows, boxes, legacy, border)
        if not assertions["differences"] or len(assertions["checks"]) != (22 if border else 8):
            raise ValueError("incomplete scroll-area comparison")
        panel = dict(file=name, line=i, kind="geometry", property="", expected=[], status="failed",
                     actual=boxes, used_edges=_edges(query), **query, **assertions)
        yield panel, model, control


def _controls(model):
    query, x, y, boxes, _, scroll = model
    for axis, tracks in (("columns", x), ("rows", y)):
        yield dict(query, kind="resolved", property="grid-template-"+axis), " ".join(f"{n}px" for n in tracks)
    data = [*boxes, ":", *_edges(query), ":", *scroll]
    yield dict(query, kind="geometry", context=dict(query["context"], measure_scroll=True)), " ".join(map(str, data))


def verify(grid, checks):
    work, results = [], {}
    for name in PIN:
        candidates = [c for c in checks if c.get("file") == name and c.get("status") == "failed"]
        if not candidates:
            continue
        by_line = {c.get("line"): c for c in candidates}
        for panel, model, control in panels(name, (grid/name).read_bytes()):
            row = by_line.get(panel["line"], {})
            if type(row.get("id")) is not int or row != panel | dict(id=row["id"]):
                continue
            probes = [*_controls(model), *_controls(control)]
            work.append((row, model, control, probes))
    answers = protocol.run([q for *_, probes in work for q, _ in probes]) if work else []
    if len(answers) != 6*len(work):
        return {}
    for i, (row, model, control, probes) in enumerate(work):
        if any(status != "ok" or got.replace(":", " : ").split() != expected.split()
               for (status, got), (_, expected) in zip(answers[6*i:6*i+6], probes, strict=True)):
            continue
        results[row["id"]] = dict(rule="single-auto-scrollable-padding-edge",
                                  spec="https://www.w3.org/TR/css-grid-2/#abspos-items",
                                  overflow_spec="https://www.w3.org/TR/css-overflow-3/#scrollable",
                                  resolution="https://github.com/w3c/csswg-drafts/issues/13930",
                                  columns=model[1], rows=model[2], host_width=model[3][2],
                                  scroll_width=model[5][0], control_width=control[3][2],
                                  control_scroll_width=control[5][0], control_rects=control[3],
                                  assertion_lines=sorted({d["line"] for d in row["differences"]}))
    return results
