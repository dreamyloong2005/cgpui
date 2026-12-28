"""Inert panels, nested boxes and the small selector vocabulary of their controls."""
import re
from urllib.parse import urljoin

from grid_wpt_support.png import describe
from .geometry_svg import SVG, svg_root
from .position_source import declarations
from .reference_source import Diagram


class Panel(Diagram):
    def __init__(self, path, url):
        self.base = path.parents[url.count("/") - 1]
        self.scripts, self.headings = [], []
        self.ahem = self.current_direction = False
        super().__init__(path, url)

    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if len(data) != len(attrs):
            raise ValueError("duplicate attributes")
        if tag == "link" and data.get("rel") == "stylesheet" and data.get("href") == "/fonts/ahem.css":
            self.ahem = True
            return
        if (tag == "link" and data.keys() == {"rel", "href"} and data["rel"] == "stylesheet" and
                urljoin(self.url, data["href"]) == "/css/css-flexbox/support/flexbox.css"):
            self.styles.append((self.base / "css/css-flexbox/support/flexbox.css").read_text(encoding="utf-8"))
            return
        if tag == "br" and not attrs and self.stack and self.stack[-1].get("text"):
            self.stack[-1]["text"] += "\0"
            return
        if tag in ("script", "h1") and not attrs and not self.section and not self.stack:
            self.section = tag
            return
        if tag == "span" and self.section == "h1" and data == {"id": "current_direction"}:
            self.current_direction = True
            return
        if tag == "img":
            size, fill = self._image(data.pop("src"))
            super().handle_starttag("div", list(data.items()))
            self.stack[-1].update(tag="img", image=size, fill=fill)
            return super().handle_endtag("div")
        if tag in ("div", "span", "li", "ul") or (tag == "p" and self.stack):
            super().handle_starttag("div", attrs)
            self.stack[-1]["tag"] = tag
        else:
            super().handle_starttag(tag, attrs)

    def handle_startendtag(self, tag, attrs):
        if tag == "img":
            return self.handle_starttag(tag, attrs)
        super().handle_startendtag(tag, attrs)

    def handle_endtag(self, tag):
        if tag in ("div", "span", "li", "ul") or (tag == "p" and self.stack):
            if not self.stack or self.stack[-1]["tag"] != tag:
                raise ValueError("unexpected panel end tag")
            return super().handle_endtag("div")
        super().handle_endtag(tag)

    def handle_data(self, data):
        if self.section == "script":
            self.scripts.append(data)
        elif self.section == "h1":
            self.headings.append(data)
        elif self.stack and data.strip():
            node = self.stack[-1]
            content = data.strip()
            if ("text" in node and not node["text"].endswith("\0")) or not re.fullmatch(r"[A-Za-z0-9 !:-]+", content):
                raise ValueError("mixed text contents")
            node["text"] = node.get("text", "") + content
        else:
            super().handle_data(data)

    def _image(self, source):
        if source == f'data:image/svg+xml,<svg xmlns="{SVG}" />':
            node = {"attrs": {}}
            svg_root(node, {"xmlns": SVG})
            return node["image"], None
        url = urljoin(self.url, source)
        if url in {"/css/support/1x1-green.png", "/css/css-flexbox/support/20x50-green.png"}:
            info = describe((self.base / url.lstrip("/")).read_bytes())
            fill = int.from_bytes(bytes(info.pop("image_" + channel) for channel in "rgb"), "big")
            return info, fill
        svg = re.fullmatch(r"""data:image/svg\+xml,<svg xmlns='http://www.w3.org/2000/svg' """
                           r"""width='(\d+)' height='(\d+)'><rect fill='green' """
                           r"""width='\1' height='\2'/></svg>""", source)
        if not svg:
            raise ValueError("unsupported image source")
        return dict(image_width=int(svg[1]), image_height=int(svg[2])), 0x008000


def _simple(node, selector, index):
    if selector == "*":
        return True
    if selector == "span ~ span":
        return node["tag"] == "span" and index > 1
    match = re.fullmatch(r"([a-z]*)(#[\w-]+|(?:\.[\w-]+)*)(?::nth-child\((\d+)\))?", selector)
    if not match or not selector:
        raise ValueError("unmodeled panel selector: " + selector)
    tag, key, nth = match.groups()
    if tag and tag != node["tag"] or nth and int(nth) != index:
        return False
    if key.startswith("#"):
        return key[1:] == node["attrs"].get("id")
    return set(key.split(".")[1:]) <= set(node["attrs"].get("class", "").split())


def _matches(chain, selector, index):
    if " > " in selector:
        keys = selector.split(" > ")
        return len(chain) >= len(keys) and all(_simple(n, k, index) for n, k in zip(chain[-len(keys):], keys))
    if " " in selector and "~" not in selector:
        parent, child = selector.split()
        return _simple(chain[-1], child, index) and any(_simple(n, parent, 0) for n in chain[:-1])
    return _simple(chain[-1], selector, index)


def cascade(doc, em):
    def unit(m):
        v = float(m[1]) * em
        if not v.is_integer():
            raise ValueError("nonintegral em")
        return f"{int(v)}px"

    css = re.sub(r"/\*.*?\*/", " ", "\n".join(doc.styles), flags=re.S).strip()
    rules, body = [], {}
    while css:
        rule = re.match(r"([^{}]+)\{([^{}]*)\}\s*", css)
        if not rule:
            raise ValueError("unmodeled panel CSS")
        props = dict(declarations(re.sub(r"(\d+(?:\.\d+)?)em\b", unit, rule[2])))
        for key in rule[1].split(","):
            key = key.strip()
            if key == "body":
                body.update(props)
                continue
            rank = (key.count("#"), key.count(".") + key.count(":"), len(re.findall(r"(?:^| )[a-z]+", key)))
            rules.append((rank, key, props))
        css = css[rule.end():]
    rules.sort(key=lambda entry: entry[0])
    if body not in ({}, {"margin": "0"}, {"font": "20px/1 Ahem", "color": "green"}):
        raise ValueError("unmodeled panel body")
    doc.available = 800 if "margin" in body or any(k == "*" and p.get("margin") == "0" for _, k, p in rules) else 784

    def visit(nodes, ancestors):
        for index, node in enumerate(nodes, 1):
            style = {k: v for k, v in body.items() if k != "margin"}
            if ancestors:
                for name in ("direction", "writing-mode", "line-height", "font-family", "font-size", "font", "color"):
                    if name in ancestors[-1]["style"]:
                        style[name] = ancestors[-1]["style"][name]
            for _, key, props in rules:
                if _matches([*ancestors, node], key, index):
                    style.update(props)
            style.update(declarations(node["attrs"].get("style", "")))
            if node["tag"] == "p" and "margin" not in style:
                style.setdefault("margin-top", f"{em}px")
                style.setdefault("margin-bottom", f"{em}px")
            if style.get("font-size") == "100%":
                style["font-size"] = f"{em}px"
            if style.get("line-height") == "1":
                style["line-height"] = style.get("font-size", f"{em}px")
            if "text" in node and node["children"]:
                raise ValueError("unexpected anonymous item")
            node["style"] = style
            visit(node["children"], [*ancestors, node])
    visit(doc.roots, [])
