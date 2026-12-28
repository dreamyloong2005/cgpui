"""Read generated siblings and anonymous runs without flattening adjacent items."""
import re
from urllib.parse import urljoin

from .flow_figure_assets import resource
from .flows_source import cascade
from .geometry_bitmap import png_dimensions
from .position_source import declarations
from .reference_alignment_source import Alignment


class Runs(Alignment):
    def handle_starttag(self, tag, attrs):
        if tag == "b" and not attrs and len(self.stack) == 1:
            super().handle_starttag("div", [])
            self.stack[-1]["bold"] = True
            return
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "b" and self.stack and self.stack[-1].get("bold"):
            return super().handle_endtag("div")
        super().handle_endtag(tag)

    def handle_startendtag(self, tag, attrs):
        if tag == "div" and self.url.endswith(".xhtml"):
            self.handle_starttag(tag, attrs)
            return self.handle_endtag(tag)
        super().handle_startendtag(tag, attrs)

    def _image(self, source):
        if source != "support/solidblue.png":
            raise ValueError("unknown run image")
        url = urljoin(self.url, source)
        path = self.base / url.lstrip("/")
        image = png_dimensions(path)
        return image, resource(path, url, image)

    def handle_data(self, data):
        if len(self.stack) == 1 and re.fullmatch(r"[ \t\r\n]+", data):
            host = self.stack[0]
            i = len(host["children"])
            gaps = host.setdefault("gaps", {})
            gaps[i] = gaps.get(i, "") + data
        elif len(self.stack) == 1 and data.strip():
            self.stack[0]["children"].append(dict(tag="anonymous", attrs={}, children=[], text=data))
        elif len(self.stack) == 2 and data.strip() and not self.stack[-1].get("text"):
            self.stack[-1]["text"] = data
        else:
            super().handle_data(data)

    def resolve(self, em):
        css = re.sub(r"/\*.*?\*/", "", "\n".join(self.styles), flags=re.S)
        rx = r"(?:div)?\.(\w+)::(before|after)\s*\{([^{}]*)\}"
        classes = set()
        for name, kind, raw in re.findall(rx, css):
            props = dict(declarations(raw))
            table = props.pop("display", None)
            if table not in (None, "table-row", "table-cell"):
                raise ValueError("unsupported generated display")
            if kind in classes or props.keys() - {"content", "background", "order", "align-self"}:
                raise ValueError("unsupported pseudo element")
            classes.add(kind)
            content = re.fullmatch(r"'(\w+)'", props.pop("content"))
            if not content:
                raise ValueError("unsupported generated content")
            for host in self.roots:
                if name in host["attrs"]["class"].split():
                    children = host["children"]
                    inline = ";".join(f"{k}:{v}" for k, v in props.items())
                    node = dict(tag=kind, attrs=dict(style=inline), children=[], text=content[1], table=table)
                    children.insert(0 if kind == "before" else len(children), node)
        self.styles = [re.sub(r"-webkit-([\w-]+):\s*(?:-webkit-)?([\w-]+);\s*(?=\1:\s*\2;)", "",
                              re.sub(rx, "", css))]
        cascade(self, em)
        for host in self.roots:
            for child in host["children"]:
                if child["children"]:
                    raise ValueError("nested run")
                if child.get("text") and host["style"].get("white-space") != "pre":
                    child["text"] = " ".join(child["text"].split())
