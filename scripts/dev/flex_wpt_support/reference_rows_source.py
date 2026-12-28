"""Inert spanned rows. Only convert em lengths; keep author flex syntax intact."""
import re

from .position_source import declarations
from .reference_source import Diagram


class RowSource(Diagram):
    def __init__(self, path, url):
        self.ahem = False
        self.trailing = False
        super().__init__(path, url)

    def handle_starttag(self, tag, attrs):
        if tag == "link" and dict(attrs) == {"rel": "flags", "content": "ahem"}:
            return
        if tag == "link" and dict(attrs) == {"rel": "stylesheet", "type": "text/css", "href": "/fonts/ahem.css"}:
            self.ahem = True
            return
        if tag == "span":
            if len(self.stack) != 1 or dict(attrs).keys() - {"class"}:
                raise ValueError("unsupported label markup")
            super().handle_starttag("div", attrs)
        elif tag == "p" and not attrs and self.roots and not (self.stack or self.section or self.caption):
            self.trailing = True
            self.section = "p"
        elif tag == "div" and self.stack:
            raise ValueError("nested spanned rows")
        else:
            super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag in ("div", "span") and len(self.stack) != (2 if tag == "span" else 1):
            raise ValueError("unmatched spanned row")
        super().handle_endtag("div" if tag == "span" else tag)

    def handle_data(self, data):
        if len(self.stack) == 2:
            if "text" in self.stack[-1] or not re.fullmatch(r"[A-Za-z]+", data):
                raise ValueError("expected a single word per span")
            self.stack[-1]["text"] = data
        else:
            super().handle_data(data)


def _resolve(value, em):
    def size(m):
        n = float(m[1]) * em
        if not n.is_integer():
            raise ValueError("nonintegral em conversion")
        return f"{int(n)}px"
    return re.sub(r"(?<!\S)(\d+(?:\.\d+)?)em(?=\s|$)", size, value)


def rows(path, url, em):
    doc = RowSource(path, url)
    doc.clear = False
    css = re.sub(r"/\*.*?\*/", " ", "\n".join(doc.styles), flags=re.S).strip()
    rules = []
    while css:
        rule = re.match(r"([^{}]+)\{([^{}]*)\}\s*", css)
        if not rule:
            raise ValueError("unsupported span rule")
        name, props = rule[1].strip(), rule[2]
        declarations_px = {k: _resolve(v, em) for k, v in declarations(props)}
        css = css[rule.end():]
        if name == "div::after" and declarations_px == {"content": '""', "clear": "both", "display": "block"}:
            doc.clear = True
            continue
        if name == "span:first-child":
            name = "span:nth-child(1)"
        if name == "div + div":
            rules.append(((False, False, True), lambda root, node, i: not i and root is not doc.roots[0],
                          declarations_px))
            continue
        match = re.fullmatch(r"(?:#([\w-]+) )?(div|span)(?:#([\w-]+)|:nth-child\(([1-4])\)|(\+span))?", name)
        if not match and not re.fullmatch(r"\.\w+", name):
            raise ValueError("unsupported row selector")
        parent, tag, host, nth, adjacent = match.groups() if match else (None, "span", None, None, None)
        def applies(root, node, i, p=parent or host, n=nth, adj=adjacent, container=tag == "div",
                    cls=None if match else name[1:]):
            return ((not p or p == root["attrs"].get("id")) and (container == (not i))
                    and (not n or int(n) == i) and (not adj or i > 1)
                    and (not cls or cls in node["attrs"].get("class", "").split()))
        rules.append(((bool(parent or host), bool(nth or not match), bool(adjacent)), applies, declarations_px))
    for root in doc.roots:
        if root["attrs"].keys() - {"id"} or not root["children"]:
            raise ValueError("unknown host")
        for i, node in enumerate([root, *root["children"]]):
            style = {}
            for _, applies, props in sorted(rules, key=lambda r: r[0]):
                if applies(root, node, i):
                    style.update(props)
            if style.get("font-family") != ("ahem" if doc.ahem else None):
                raise ValueError("unexpected font-family")
            node["style"] = style
    return doc
