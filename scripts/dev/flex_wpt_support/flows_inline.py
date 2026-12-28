"""Inline shrink-to-fit, anonymous runs and vertical-align on blockified items."""
import re

from .flows_source import Panel
from . import line_runs_paint
from .geometry_text import text_fields
from .position_style import px


class Inline(Panel):
    def handle_data(self, data):
        if (self.stack and self.stack[-1]["attrs"].get("class") == "flexbox" and data.strip()
                and not self.section):
            self.stack[-1]["children"].append(dict(tag="#text", attrs={}, text=" ".join(data.split()), children=[]))
        else:
            super().handle_data(data)

    def handle_startendtag(self, tag, attrs):
        if tag != "input":
            return super().handle_startendtag(tag, attrs)
        data = dict(attrs)
        if (len(data) != len(attrs) or not self.stack or data != {"type": "radio"} and
                (data.keys() != {"type", "value"} or data["type"] != "text")):
            raise ValueError("unsupported form control")
        super().handle_starttag("div", [])
        node = self.stack[-1]
        super().handle_endtag("div")
        node.update(tag="input", attrs=data)


def _run(text, face, em, marker):
    run = text_fields(dict(text=text, default_family=face), {"font-size": f"{em}px"})
    run["text_" + marker] = True
    return run


def _inline(subject, target, face, em):
    box, = subject["children"]
    control, = target["children"]
    s, t = box["style"], control["style"]
    if (subject["style"] != {"position": "relative"} or subject["style"] != target["style"]
            or s != dict(t, display="inline-flex") or t["display"] != "inline-block"
            or s.keys() != {"display", "margin-top", "background"} or s["background"] != "green"
            or box["text"] != control["text"] or " " in box["text"] or box["children"] or control["children"]):
        raise ValueError("expected matching single-run inline blocks")
    root = dict(style="display:inline-flex", margin_top=px(s["margin-top"]),
                children=[_run(box["text"], face, em, "anonymous")])
    probe = dict(_run(control["text"], face, em, "label"), measure_text=True)
    return root, [probe]


def _items(subject, target, face, em):
    s, t = subject["style"], target["style"]
    widgets = s.get("align-items") == "flex-start"
    if widgets:
        if s != {"display": "flex", "align-items": "flex-start"} or t:
            raise ValueError("expected a flex-start control row")
    elif s != {"display": "flex", "background-color": "lightgrey"} or s != t:
        raise ValueError("unsupported vertical-align comparison")
    boxes, probes = [], []
    for item, ref in zip(subject["children"], target["children"], strict=True):
        css = item["style"]
        if item["tag"] != ref["tag"] or item["children"] or ref["children"]:
            raise ValueError("different inline item structure")
        if widgets:
            if (item["tag"] != "input" or item["attrs"] != ref["attrs"] or css != {
                    "margin": "0", "padding": "0", "vertical-align": "middle"} or ref["style"] != {
                    "margin": "0", "padding": "0", "vertical-align": "top", "float": "left"}):
                raise ValueError("expected matching floated controls")
            if item["attrs"]["type"] == "radio":
                box, probe = dict(radio_em=em), dict(radio_em=em)
            else:
                box = _run(item["attrs"]["value"], face, em, "input")
                probe = dict(box, measure_text=True)
        else:
            generated = item["tag"] == "#text"
            if (ref["style"] or item["text"] != ref["text"] or
                    (css if generated else css.keys() != {"vertical-align"} or
                     not re.fullmatch(r"\d+px", css["vertical-align"]))):
                raise ValueError("different label controls")
            box = _run(item["text"], face, em, "anonymous" if generated else "label")
            probe = dict(_run(ref["text"], face, em, "label"), measure_text=True)
        if "vertical-align" in css:
            box["style"] = "vertical-align:" + css["vertical-align"]
        boxes.append(box)
        probes.append(probe)
    style = "display:flex;align-items:flex-start" if widgets else "display:flex"
    return dict(style=style, children=boxes), probes


def build(test, target, face, em):
    row, = test.roots
    control, = target.roots
    if test.scripts or target.scripts:
        raise ValueError("dynamic inline runs are not supported")
    inline = "position" in row["style"]
    root, probes = (_inline if inline else _items)(row, control, face, em)
    root.update(available_width=test.available)
    plan = dict(inline=inline, available=target.available)
    return dict(boxes=[root, *probes], expected=plan, comparison="inline-native-runs",
                **line_runs_paint.pair(row, control, inline))


def compare(case, results):
    actual, *readings = results
    x, height, items = 0, 0, []
    for probe in readings:
        (left, top, w, h), = probe
        if left or top or w <= 0 or h <= 0:
            raise ValueError("invalid inline probe")
        items.append([x, 0, w, h])
        x += w
        height = max(h, height)
    plan = case["expected"]
    if not items or x > plan["available"]:
        raise ValueError("unexpected wrapping")
    target = [[0, 0, x if plan["inline"] else plan["available"], height], *items]
    error = max(abs(a - b) for rect, goal in zip(actual, target, strict=True)
                for a, b in zip(rect, goal, strict=True))
    return dict(status="passed" if error <= .001 else "failed", actual=actual,
                control=target, probes=readings, max_difference=error)
