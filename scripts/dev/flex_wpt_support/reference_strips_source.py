"""Narrow XHTML div syntax used by the many-panel alignment strip tests."""
import re

from .position_source import Source, cascade, declarations
from .position_style import SIDES, edges, px


class StripSource(Source):
    def handle_startendtag(self, tag, attrs):
        if tag == "div":
            self.handle_starttag(tag, attrs)
            self.handle_endtag(tag)
        else:
            super().handle_startendtag(tag, attrs)


def read(path, url, source=StripSource):
    doc = source(path, url)
    if doc.scripts or doc.caption:
        raise ValueError("unexpected strip text or script")
    styles, body = [], {}
    for css in doc.styles:
        css = re.sub(r"<!--.*?-->|/\*.*?\*/", " ", css, flags=re.S).strip()
        while css:
            rule = re.match(r"([^{}]+)\{([^{}]*)\}\s*", css)
            if not rule:
                raise ValueError("unsupported strip CSS")
            css = css[rule.end():]
            for selector in rule[1].split(","):
                key = re.sub(r"^div\.", ".", selector.strip())
                if key == "body":
                    body.update(declarations(rule[2]))
                else:
                    styles.append(key + "{" + rule[2] + "}")
    if body.keys() - {"margin-top", "margin-left", "line-height"}:
        raise ValueError("unsupported strip body")
    doc.styles = styles
    cascade(doc)
    doc.origin = [px(body.get(key, "8px")) for key in ("margin-left", "margin-top")]
    return doc


def length(v):
    if re.fullmatch(r"-?\d+\.\d+px", v):
        return float(v[:-2])
    match = re.fullmatch(r"calc\((?:(\d+)px \+ )?(\d+)px / (\d+)\)", v)
    if match:
        return int(match[1] or 0) + int(match[2]) / int(match[3])
    return px(v)


def geometry(node, *, control=False, root=False):
    s = node["style"]
    sizes = {"width", "height", "min-width", "min-height", "max-width", "max-height"}
    css = {"flex", "flex-direction", "justify-content", "writing-mode", "direction", "flex-wrap"}
    allowed = {"margin", "padding", "display", "background", "border", "border-style", "border-color",
               "line-height", "vertical-align", "font-size", "clear", "float"} | sizes
    for side in SIDES:
        allowed.update((f"margin-{side}", f"padding-{side}", f"border-{side}-width"))
    if s.keys() - allowed - (set() if control else css):
        raise ValueError("unsupported strip property")
    if (not root and (node["children"] or "float" in s or "clear" in s)
            or s.get("vertical-align") not in (None, "top")):
        raise ValueError("unsupported strip content")
    margin = edges({"margin": s.get("margin", "0")}, "margin", auto=not control)
    box = edges(s, "padding")
    thick, kind, color = "0", "none", "black"
    if s.get("border", "0") != "0":
        thick, kind, color = s["border"].split()
    border = {}
    for side in SIDES:
        if "margin-" + side in s:
            v = s["margin-" + side]
            margin["margin_" + side] = "auto" if v == "auto" and not control else length(v)
        n = px(s.get("border-" + side + "-width", thick))
        if n:
            box["border_" + side] = n
            border[side] = [n, s.get("border-style", kind), s.get("border-color", color)]
    if not root:
        box.update(margin)
    box.update({k.replace("-", "_"): length(v) for k, v in s.items() if k in sizes})
    box["style"] = ";".join(f"{k}:{v}" for k, v in s.items() if k in css)
    if root and not control and s.get("float") == "left":
        box["shrink_to_fit"] = True
    return box, (s.get("background"), border), margin
