"""Read the alternate height animation without flattening the flex item subtree."""
import re

from .flows_source import Panel, cascade
from .position_style import dimensions, px
from .reference_css import COLORS


class Alternate(Panel):
    def handle_endtag(self, tag):
        if tag == "div" and not self.stack and not self.section and self.roots:
            return  # HTML ignores the unmatched final div end tag in this source.
        super().handle_endtag(tag)


def collect(path, row, em):
    doc = Alternate(path, row["urls"][0])
    if doc.scripts or doc.headings or not doc.caption:
        raise ValueError("unexpected animation document")
    style, = doc.styles
    keys = re.match(r"@keyframes\s+(\w+)\s*\{\s*0%\s*\{\s*height:\s*(\d+px);\s*\}"
                    r"\s*100%\s*\{\s*height:\s*(\d+px);\s*\}\s*\}", style)
    if not keys:
        raise ValueError("unexpected height keyframes")
    doc.styles = [style[keys.end():]]
    cascade(doc, em)
    outer, = doc.roots
    host, = outer["children"]
    if outer["style"] or host["style"].get("display") != "flex":
        raise ValueError("unexpected animated container")

    def read(node, child=True):
        style = dict(node["style"])
        color = COLORS[style.pop("background-color", "transparent")]
        ink.append([-1 if color is None else color, 0])
        anim = style.pop("animation", None)
        if anim:
            name, delay, repeat, direction = anim.split()
            if (name, repeat, direction) != (keys[1], "infinite", "alternate") or style["height"] != keys[2]:
                raise ValueError("unexpected animation parameters")
            targets.append((len(ink)-1, int(re.fullmatch(r"(\d+)ms", delay)[1])))
        if node.get("text") or node["tag"] != "div":
            raise ValueError("expected plain block content")
        box, _ = dimensions(style, child=child)
        return dict(box, children=[read(n) for n in node["children"]])

    ink, targets = [], []
    box = read(host, False)
    (index, duration), = targets
    if len(box["children"]) != 4 or any(len(n["children"]) != 1 for n in box["children"]):
        raise ValueError("expected four content-bearing items")
    return dict(box=box, ink=ink, target=index, property="height", end=str(px(keys[3])), duration=duration)
