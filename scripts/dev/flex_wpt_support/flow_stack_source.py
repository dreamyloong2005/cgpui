"""Read static block siblings, inline labels and explicit display transitions."""
import re

from .flows_source import Panel, cascade
from .position_style import PALETTE, px
from .reference_alignment_source import geometry
from .reference_source import local_pair

COLORS = PALETTE | dict(salmon=0xfa8072) | {"#CCC": 0xcccccc, "#F00": 0xff0000, "#00F": 255, "#FFF": 0xffffff}


class Sheet(Panel):
    font = None

    def handle_starttag(self, tag, attrs):
        if tag == "link" and dict(attrs).get("rel") == "bookmark":
            return
        if tag == "img" and not dict(attrs).keys() - {"style", "class"}:
            super().handle_starttag("div", attrs)
            node = self.stack[-1]
            super().handle_endtag("div")
            node["tag"] = "img"
            return
        super().handle_starttag(tag, attrs)

    def handle_data(self, data):
        if len(self.stack) == 1 and data.startswith("The green boxes should be"):
            self.caption.append(data)
            return
        super().handle_data(data)

    def close(self):
        super().close()
        if len(self.stack) == 2 and self.caption and self.caption[0].startswith("The green boxes should be"):
            if any(n["attrs"] for n in self.stack):
                raise ValueError("unexpected caption wrappers")
            self.roots = self.stack[-1]["children"]
            self.stack.clear()
        if self.headings or self.scripts:
            raise ValueError("unexpected dynamic content")

    def resolve(self):
        css = "\n".join(self.styles).replace(":first-child", ":nth-child(1)")
        body = re.search(r"body\s*\{\s*font:\s*(\d+)px\s+(sans-serif)\s*;?\s*\}", css)
        if body:
            self.font = (body[2], int(body[1]))
            css = css.replace(body[0], "")
        self.styles = [css]
        cascade(self, 16)


def leaf(n):
    s = dict(n["style"])
    rgb = COLORS[s.pop("background-color", s.pop("background", "transparent"))]
    if n.get("text") or n["children"] or rgb is None:
        raise ValueError("expected solid leaf")
    ink = dict(fill=rgb, positioned="z-index" in s or "position" in s, z=int(s.pop("z-index", 0)))
    box = geometry(s)
    if n["tag"] == "img":
        box["pending_image"] = True
    return box, ink


def rect(s):
    return [px(s.get("left", "0")), px(s.get("top", "0")), px(s["width"]), px(s["height"]),
            COLORS[s["background-color"]]]


def read(path, row, browser):
    ref, rel = row["references"][0]
    if rel != "==" or len(row["references"]) != 1:
        raise ValueError("invalid control")
    if path.name.startswith("text-overflow-"):
        from . import flow_stack_text_clip
        return flow_stack_text_clip.read(path, row, ref, browser)
    if ref == "/css/reference/ref-filled-green-100px-square.xht":
        from .flow_stack_transition import transition
        return transition(path, row, ref)
    test, target = local_pair(path, row, ref, Sheet, folder="reference" if "/reference/" in ref else None)
    test.resolve()
    target.resolve()
    if test.caption != target.caption or test.font != target.font:
        raise ValueError("different captions or typefaces")
    if test.roots[0]["style"].get("position") == "relative":
        from .flow_stack_siblings import siblings
        return siblings(test, target)
    if target.roots[0]["children"]:
        from .flow_stack_text import labels
        return labels(test, target, browser)
    root, = test.roots
    other, = target.roots
    if root["style"]["display"] != "flex" or other.get("text") or other["style"].keys() != {
            "width", "height", "background-color"}:
        raise ValueError("unexpected rectangle control")
    items, ink = zip(*(leaf(n) for n in root["children"]))
    box = dict(geometry(root["style"], False), children=list(items))
    layer = dict(index=0, ink=[dict(fill=None), *ink], level=0, offset=[0]*4, floating=False, absolute=False)
    return dict(kind="paint", comparison="native-paint-list-rgb", boxes=[box], layers=[layer],
                expected=[rect(other["style"])])
