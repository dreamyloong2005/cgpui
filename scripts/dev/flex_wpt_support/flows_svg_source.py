"""Inert SVG resources: measure their viewport, never their path bounding box."""
import re
from urllib.parse import unquote

from .flows_source import Panel, cascade
from .geometry_svg import SVG, svg_root


def _image(viewbox=None):
    node, attrs = {"attrs": {}}, {"xmlns": SVG}
    if viewbox:
        attrs["viewbox"] = viewbox
    svg_root(node, attrs)
    return node["image"]


class Symbols(Panel):
    def __init__(self, path, url):
        self.definition = None
        self.resource = None
        super().__init__(path, url)
        if not self.resource or self.definition:
            raise ValueError("incomplete symbol resource")
        css, = self.styles
        font = re.match(r"body\s*\{\s*font:\s*(\d+px) sans-serif;\s*margin:\s*0;\s*\}", css)
        if not font:
            raise ValueError("expected an unstyled sans-serif body")
        self.font = {"font-size": font[1], "font-family": "sans-serif"}
        self.styles = ["body { margin:0; }" + css[font.end():]]
        cascade(self, 16)

    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if self.definition or tag == "svg" and not self.stack:
            if (self.definition is None and tag == "svg" and attrs == [("style", "display:none")]
                    and not self.resource and not self.roots and not self.section):
                self.definition = "svg"
            elif (self.definition == "svg" and tag == "symbol" and len(attrs) == 2
                  and data.keys() == {"id", "viewbox"} and not self.resource
                  and re.fullmatch(r"[\w-]+", data["id"]) and data["viewbox"] == "0 0 512 512"):
                self.definition, self.resource = "symbol", data
            else:
                raise ValueError("unexpected SVG definition")
        elif tag == "svg":
            if not self.resource or len(attrs) != 1 or "style" not in data:
                raise ValueError("unexpected inline SVG")
            super().handle_starttag("div", attrs)
            # A viewBox on the referenced symbol is not a viewBox on this root.
            self.stack[-1].update(tag="svg", image=_image())
        else:
            super().handle_starttag(tag, attrs)

    def handle_startendtag(self, tag, attrs):
        if self.definition == "symbol" and tag == "path" and "path" not in self.resource:
            self.resource["path"] = _path(attrs)
        elif self.stack and self.stack[-1]["tag"] == "svg" and "shape" not in self.stack[-1]:
            if tag == "use" and attrs == [("href", "#" + self.resource["id"])]:
                self.stack[-1]["shape"] = "symbol"
            elif tag == "path":
                self.stack[-1]["shape"] = _path(attrs)
            else:
                raise ValueError("unrecognized or external SVG resource")
        else:
            super().handle_startendtag(tag, attrs)

    def handle_endtag(self, tag):
        if self.definition:
            if tag != self.definition or "path" not in (self.resource or {}):
                raise ValueError("incomplete SVG definition")
            self.definition = "svg" if tag == "symbol" else None
        elif tag == "svg" and self.stack and self.stack[-1]["tag"] == "svg" and "shape" in self.stack[-1]:
            node = self.stack[-1]
            node["tag"] = "div"
            super().handle_endtag("div")
            node["tag"] = "svg"
        else:
            super().handle_endtag(tag)

    def _image(self, source):
        match = re.fullmatch(r"data:image/svg\+xml,<svg xmlns='http://www.w3.org/2000/svg' "
                             r"viewBox='0 0 (\d+) (\d+)'><rect width='\1' height='\2' "
                             r"fill='green'/></svg>", unquote(source))
        if not match:
            raise ValueError("unknown SVG image")
        return _image("0 0 " + match[1] + " " + match[2]), 0x008000


def _path(attrs):
    (key, d), = attrs
    if key != "d" or not re.fullmatch(r"(?:M\d+ \d+(?:[VH]\d+)+z)+", d):
        raise ValueError("unexpected icon path")
    return d
