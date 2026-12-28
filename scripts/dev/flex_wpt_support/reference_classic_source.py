"""Inert Opera Flexbox panels, including empty blocks and generated siblings."""
import re

from .flows_source import Panel, cascade
from .position_source import declarations
from .position_style import edges, px
from .reference_alignment_source import geometry, run


class Classic(Panel):
    def __init__(self, path, url):
        self.cleared = False
        self.prose = []
        self.body_width = None
        super().__init__(path, url)
        if self.headings or self.scripts:
            raise ValueError("unexpected script or heading")

    def handle_starttag(self, tag, attrs):
        if tag == "link" and dict(attrs).get("rel") == "flags":
            return
        if tag in ("object", "h1") and not attrs:
            super().handle_starttag("div", attrs)
            self.stack[-1]["tag"] = tag
            return
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag in ("object", "h1") and self.stack and self.stack[-1]["tag"] == tag:
            self.stack[-1]["tag"] = "div"
            node = self.stack[-1]
            super().handle_endtag("div")
            node["tag"] = "heading" if tag == "h1" else tag
            return
        super().handle_endtag(tag)

    def handle_data(self, data):
        if not self.stack and not self.section and data.strip().startswith("This test makes sure"):
            self.prose.append(" ".join(data.split()))
            return
        if self.stack and data.strip() and not self.stack[-1].get("text"):
            self.stack[-1]["text"] = " ".join(data.split())
            return
        super().handle_data(data)

    def font_size(self):
        font, = re.findall(r'font:\s*(\d+px)\s+"Ahem"', "\n".join(self.styles))
        return px(font)

    def resolve(self, em):
        outer = self.roots[0]
        css = re.sub(r"/\*.*?\*/", "", "\n".join(self.styles), flags=re.S)
        css = re.sub(r"\bh1(?=\s*\{)", "heading", css)
        css = css.replace("1.2em", f"{1.2 * em}px")
        css = re.sub(r"\s*>\s*", " > ", css)
        css = re.sub(r"span\s*~\s*span", "span ~ span", css)
        css = re.sub(r"span\s*\+\s*span\s*\+\s*span", "span:nth-child(3)", css)
        css = re.sub(r"span\s*\+\s*span", "span ~ span", css)
        if "body > div" in css:
            if len(self.roots) != 1 or outer["attrs"]:
                raise ValueError("unexpected outer div")
            outer["attrs"]["id"] = "direct"
            css = css.replace("body > div", "#direct")
        if ":last-child" in css:
            if len(self.roots) != 1:
                raise ValueError("ambiguous last child")
            parent = outer if len(outer["children"]) > 1 else outer["children"][0]
            css = css.replace(":last-child", f':nth-child({len(parent["children"])})')
        css = css.replace(":first-child", ":nth-child(1)")
        body = re.search(r"body\s*\{([^{}]*)\}", css)
        if body:
            declarations_body = dict(declarations(body[1]))
            if "width" in declarations_body:
                self.body_width = px(declarations_body.pop("width"))
            if declarations_body not in ({}, {"margin": "0"}):
                raise ValueError("unknown body style")
            css = css.replace(body[0], "body { margin:0 }" if declarations_body else "")
        generated = {}
        for match in re.finditer(r"(?:^|(?<=\}))\s*div::after\s*(,\s*p)?\s*\{([^{}]*)\}", css):
            props = dict(declarations(match[2]))
            if props == {"content": '""', "display": "block", "clear": "both"}:
                self.cleared = True
            else:
                generated.update(props)
            css = css.replace(match[0], "p{" + match[2] + "}" if match[1] else "")
        if generated:
            text = generated.pop("content")
            if len(self.roots) != 1 or not re.fullmatch(r'"[a-z]+"', text):
                raise ValueError("unknown generated content")
            outer["children"].append(dict(tag="pseudo", attrs={}, text=text[1:-1], children=[]))
            css += "\npseudo{" + ";".join(f"{k}:{v}" for k, v in generated.items()) + "}"
        self.styles = [css]
        cascade(self, em)
        if self.body_width is not None:
            self.available = self.body_width


def native(node, face, em, root=False):
    s = dict(node["style"])
    for prop in ("color", "float", "vertical-align", "clear", "content", "list-style"):
        s.pop(prop, None)
    visibility = s.pop("visibility", None)
    clip = s.pop("overflow", None)
    if clip not in (None, "clip", "hidden"):
        raise ValueError("unexpected overflow")
    fraction = s.pop("height") if "." in s.get("height", "") else None
    box = geometry(s, child=not root)
    if fraction:
        box["height"] = float(fraction.removesuffix("px"))
    if clip:
        box["clip_overflow"] = True
    if visibility:
        box["style"] += ";visibility:" + visibility
    if s.get("display") in ("flex", "inline-flex"):
        box["flex"] = True
    if node.get("text"):
        fields = run(node, face, em)
        if box.get("flex"):
            box["children"] = [fields]
        else:
            box.update(fields)
    if node["children"]:
        box["children"] = [native(n, face, em) for n in node["children"]]
    return box


def available(doc, host):
    margin = edges(host["style"], "margin")
    return doc.available - margin["margin_left"] - margin["margin_right"]
