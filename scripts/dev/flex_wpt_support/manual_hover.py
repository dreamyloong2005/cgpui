"""Parse the hover target separately from the two authored float controls."""
import re

from .flows_source import Panel, _simple, cascade
from .geometry_text import text_fields
from .position_source import declarations
from .position_style import dimensions
from .reference_blocks import BODY_WIDTH
from .reference_css import COLORS


class Hover(Panel):
    def handle_starttag(self, tag, attrs):
        if tag == "p" and not attrs and len(self.roots) == 1 and not self.section and not self.stack:
            self.section = tag
        elif tag == "em" and self.section == "p" and not attrs and not self.strong:
            self.strong = True
        else:
            super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "em" and self.strong:
            self.strong = False
        else:
            super().handle_endtag(tag)


def _ink(style):
    colors = COLORS | {"pink": 0xffc0cb, "fuchsia": 0xff00ff, "#3366cc": 0x3366cc}
    return [colors[style.pop("background")] if "background" in style else -1, colors[style.pop("color", "black")]]


def split(doc):
    if (doc.scripts or doc.refs or doc.headings or len(doc.roots) != 3 or not doc.caption or
            any(n["tag"] != "div" or n["attrs"] for n in doc.roots)):
        raise ValueError("expected a hover subject and two float controls")
    source, = doc.styles
    rules = re.findall(r"([^{}]+)\{([^{}]*)\}", source)
    if "".join(k + "{" + v + "}" for k, v in rules) != source:
        raise ValueError("unexpected transition stylesheet")
    subject, controls, transitions = [], [], []
    for key, body in rules:
        for sel in map(str.strip, key.split(",")):
            if sel.startswith("div:hover "):
                transitions.append((sel.split()[1], dict(declarations(body))))
                continue
            if not re.fullmatch(r"(?:p(?:[+~]div){1,2}(?: span(?:\.ref)?)?|div|span|[.#][a-z]+)", sel):
                raise ValueError("unsupported transition selector")
            rule = sel + "{" + body + "}"
            controls.append(rule)
            if not sel.startswith("p"):
                subject.append(rule)
    doc.styles = subject
    doc.roots = doc.roots[:1]
    (selector, props), = transitions
    return selector, props, "".join(controls)


def collect(path, row, face, em):
    doc = Hover(path, row["urls"][0])
    selector, props, css = split(doc)
    prop, timing = props.pop("transition").split()
    if prop not in ("order", "flex", "flex-grow", "flex-basis", "flex-shrink") or set(props) != {prop}:
        raise ValueError("unsupported transition")
    duration = int(re.fullmatch(r"(\d+)s", timing)[1]) * 1000
    cascade(doc, em)
    host, = doc.roots
    s = dict(host["style"])
    if s.get("display") != "flex" or s.get("border") not in (None, "1px solid black"):
        raise ValueError("expected an ordinary flex panel")
    ink = [_ink(s)]
    box, _ = dimensions(s)
    box.update(children=[], available_width=BODY_WIDTH)
    targets = []
    for i, node in enumerate(host["children"], 1):
        if node["tag"] != "span" or node["children"]:
            raise ValueError("unexpected hover item")
        child_css = dict(node["style"])
        ink.append(_ink(child_css))
        child, _ = dimensions(child_css, child=True)
        child.update(text_fields(dict(text=node.get("text", ""), default_family=face), {"font-size": f"{em}px"}))
        box["children"].append(child)
        if _simple(node, selector, i):
            targets.append(i)
    target, = targets
    # Controls stay in a sandboxed browser document. They never enter native queries.
    source = path.read_text(encoding="utf-8-sig").split("</p>", 1)[1].strip()
    if not re.fullmatch(r'(?:\s|[a-z]+|</?div>|</span>|<span(?: (?:class|id)="[a-z]+")?>)+', source):
        raise ValueError("unexpected float controls")
    controls = "<!doctype html><style>" + css + "</style><p></p>" + source
    return dict(box=box, ink=ink, target=target, property=prop, end=props[prop],
                duration=duration, controls=controls)
