"""Static HTML fixtures for Grid WPT parsing tests; no network or browser."""

from dataclasses import dataclass, field
from html.parser import HTMLParser
from pathlib import Path
import re


# The pinned fixtures only use these three external stylesheets for geometry.
_STYLES = {"/css/support/" + n for n in ("grid.css", "alignment.css", "width-keyword-classes.css")}
_PLACEMENT = ("grid-column", "grid-row", "grid-area", "grid-column-start", "grid-row-start")
_CONTAINER = ("grid", "grid-template", "grid-template-columns", "grid-template-rows",
              "grid-template-areas", "align-content", "justify-content")
_RULE = re.compile(r"([^{}]+)\{([^{}]*)}")
_PX = re.compile(r"([0-9]+(?:\.[0-9]+)?)px(?:$|[ /])")


def properties(source):
    result = {}
    for declaration in source.split(";"):
        key, sep, value = declaration.partition(":")
        if sep:
            result[key.strip()] = value.strip()
    return result


def declarations(style, names=_CONTAINER):
    values = [f"{name}:{style[name]}" for name in names if name in style]
    if names == _CONTAINER and style.get("width") in ("min-content", "max-content"):
        # The legacy fixtures are horizontal; expose the intrinsic width
        # keyword through CGPUI's logical size property.
        values.append("inline-size:" + style["width"])
    return ";".join(values)


def dimensions(style, prefix=""):
    keys = ("width", "height")
    if not prefix:
        keys += ("min-width", "max-width", "min-height", "max-height")
    return {prefix + key.replace("-", "_"): float(match[1]) for key in keys
            if (match := _PX.fullmatch(style.get(key, "")))}


@dataclass
class Element:
    attrs: dict = field(default_factory=dict)
    children: list = field(default_factory=list)
    text: str = ""


class Fixture(HTMLParser):
    """Read direct div children, ID/class styles and inline test scripts."""

    def __init__(self, path: Path):
        super().__init__()
        self.path = path
        self.ids, self.parents, self.rules, self.scripts = {}, {}, {}, []
        self.stack = [Element()]
        self.feed(path.read_text(encoding="utf-8"))
        self.close()

    def add_rules(self, source):
        source = re.sub(r"/\*.*?\*/", "", source, flags=re.S)
        for match in _RULE.finditer(source):
            for key in match[1].split(","):
                self.rules.setdefault(key.strip(), {}).update(properties(match[2]))

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == "div":
            element = Element(attrs)
            parent = self.stack[-1]
            parent.children.append(element)
            self.stack.append(element)
            if name := attrs.get("id"):
                self.ids[name] = element
                self.parents[name] = parent
        if tag == "link" and attrs.get("href") in _STYLES:
            file = self.path.parent.parent.parent / "support" / Path(attrs["href"]).name
            self.add_rules(file.read_text(encoding="utf-8"))

    def handle_endtag(self, tag):
        if tag == "div" and len(self.stack) > 1:
            self.stack.pop()

    def handle_data(self, data):
        if self.lasttag == "script" and self.cdata_elem == "script":
            self.scripts.append((self.getpos()[0], data))
        elif self.lasttag == "style" and self.cdata_elem == "style":
            self.add_rules(data)
        elif len(self.stack) > 1:
            self.stack[-1].text += data

    def style(self, element):
        css = {}
        for name in element.attrs.get("class", "").split():
            css.update(self.rules.get("." + name, {}))
        css.update(self.rules.get("#" + element.attrs.get("id", ""), {}))
        css.update(properties(element.attrs.get("style", "")))
        return css

    def target(self, name="target"):
        return self.style(self.ids[name]) if name in self.ids else {}

    def context(self, name="target"):
        style = self.target(name)
        context = dimensions(style)
        font = style.get("font-size", style.get("font", ""))
        if match := _PX.match(font):
            context["em"] = float(match[1])
        if name in self.parents:
            parent = self.style(self.parents[name])
            if parent.get("container-type") in ("inline-size", "size"):
                context.update(dimensions(parent, "container_"))
            if parent.get("container-type") is None and "width" in dimensions(parent):
                context.setdefault("width", dimensions(parent)["width"])
        return context

    def children(self, name="target", placement=None):
        if name not in self.ids:
            return []
        result = []
        for node in self.ids[name].children:
            style = self.style(node)
            if placement and node.attrs.get("id") == "child":
                style.update(placement)
            child = dict(declarations=declarations(style, _PLACEMENT), **dimensions(style))
            run = " ".join(node.text.split())
            if run:
                font = self.target(name).get("font", "")
                size = _PX.match(font)
                if not (size and "Ahem" in font and re.fullmatch("[X ]+", run)):
                    raise ValueError("unsupported child text: requires font layout")
                # Ahem has a one-em advance even for a space. The intrinsic
                # widths are the longest unbreakable word and the full run.
                em = float(size[1])
                widths = {f"word_{i}": em * len(word) for i, word in enumerate(run.split())}
                child.update(widths, min_content=max(widths.values()), space_width=em,
                             max_content=em * len(run), line_height=em)
            result.append(child)
        return result
