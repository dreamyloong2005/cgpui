"""Parse vertical panels, embedded vector viewports and authenticated image resources."""
import re
from urllib.parse import urljoin
from xml.etree import ElementTree

from .flows_source import Panel, cascade
from .geometry_bitmap import png_dimensions
from .geometry_svg import SVG, svg_root
from .reference_source import local_pair
from .flow_figure_assets import resource


class Figure(Panel):
    def __init__(self, *args, **kwargs):
        self.resources = {}
        super().__init__(*args, **kwargs)

    def _image(self, source):
        url = urljoin(self.url, source)
        path = self.base / url.lstrip("/")
        if url in ("/css/css-flexbox/support/solidblue.png", "/css/css-flexbox/support/60x60-green.png"):
            image = png_dimensions(path)
            self.resources[url] = resource(path, url, image)
            return image, url
        if url != "/css/css-flexbox/support/large-green-rectangle.svg":
            raise ValueError("unknown image resource")
        svg = ElementTree.fromstring(path.read_text(encoding="utf-8"))
        rect, = svg
        attrs = dict(svg.attrib)
        view = attrs.pop("viewBox")
        data = dict(attrs={})
        svg_root(data, dict(viewbox=view))
        _, _, w, h = view.split()
        if (svg.tag != f"{{{SVG}}}svg" or rect.tag != f"{{{SVG}}}rect" or len(rect)
                or attrs != dict(width="100%", height="100%", version="1.1")
                or rect.attrib != dict(id="Background", x="0", y="0", width=w, height=h, style="fill:green;")):
            raise ValueError("unsupported SVG image")
        self.resources["green"] = resource(path, url, data["image"])
        return data["image"], "green"

    def handle_starttag(self, tag, attrs):
        if self.section == "p" and tag == "div" and not self.stack:
            super().handle_endtag("p")
        if tag == "svg" and not self.stack and len(attrs) == 2 and dict(attrs).keys() == {"viewbox", "style"}:
            data = dict(attrs)
            super().handle_starttag("div", [("style", data["style"])])
            node = self.stack[-1]
            svg_root(node, data)
            node["tag"] = "svg"
            return
        if tag == "br" and not attrs and self.stack and self.stack[-1]["children"]:
            self.stack[-1]["children"].append(dict(tag="br", attrs={}, children=[]))
            return
        super().handle_starttag(tag, attrs)

    def handle_data(self, data):
        if self.stack and re.fullmatch("[０-９]+", data):
            node = self.stack[-1]
            if "text" in node and not node["text"].endswith("\0"):
                raise ValueError("mixed digit text")
            node["text"] = node.get("text", "") + data
        else:
            super().handle_data(data)

    def handle_startendtag(self, tag, attrs):
        if tag == "br":
            return self.handle_starttag(tag, attrs)
        super().handle_startendtag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "svg" and self.stack and self.stack[-1]["tag"] == "svg":
            self.stack.pop()
            return
        super().handle_endtag(tag)


def documents(path, row):
    (ref, _), = row["references"]
    folder = "reference" if "/reference/" in ref else None
    test, control = local_pair(path, row, ref, Figure, folder=folder)
    if "".join(test.caption).strip() != "".join(control.caption).strip():
        raise ValueError("different captions")
    for doc in (test, control):
        if doc.headings or doc.scripts or doc.ahem:
            raise ValueError("unexpected dynamic content")
        cascade(doc, 16)
    if test.available != control.available:
        raise ValueError("different document widths")
    return test, control, ref
