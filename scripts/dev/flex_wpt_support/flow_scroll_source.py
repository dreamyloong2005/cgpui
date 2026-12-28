"""Read inert local scroll documents. Restrict generated content and script sources."""
import re

from .flows_source import Panel, cascade
from .position_source import declarations


class Source(Panel):
    def __init__(self, path, url):
        self.helper = None
        self.pseudo = {}
        super().__init__(path, url)

    def handle_starttag(self, tag, attrs):
        if tag == "script" and attrs == [("src", "support/scrollbars.js")]:
            if self.helper is not None or self.section or self.stack:
                raise ValueError("unexpected scroll script")
            self.helper = (self.base / "css/css-flexbox/support/scrollbars.js").read_text(encoding="utf8")
            self.section = "script"
            return
        if tag in ("table", "tr", "td") and self.stack:
            super().handle_starttag("div", attrs)
            self.stack[-1]["tag"] = tag
            return
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag in ("table", "tr", "td") and self.stack and self.stack[-1]["tag"] == tag:
            self.stack.pop()
            self.separator = False
            return
        super().handle_endtag(tag)

    def close(self):
        super().close()
        # Some controls have multiple open divs at EOF. Preserve the last
        # empty div as an actual child, rather than treating it as </div>.
        if (self.url.split("/")[-1].removesuffix(".html").removesuffix("-ref")
                in {"auto-height-column-with-border-and-padding", "percentage-padding-002"}
                and self.stack and all(n["tag"] == "div" for n in self.stack)):
            self.stack.clear()
        if len(self.stack) == 1 and self.stack[0]["tag"] == "div" and self.url.endswith(".html"):
            self.stack.pop()

    def handle_data(self, data):
        if not self.section and not self.stack and data.strip() in {
                "This test passes if no red is showing.",
                "Tests that auto-height column flexboxes with border and padding correctly size their height to their content."}:
            self.caption.append(data.strip())
        else:
            super().handle_data(data)


def _read(path, url):
    doc = Source(path, url)
    css = re.sub(r"/\*.*?\*/", "", "\n".join(doc.styles), flags=re.S)

    def pseudo(m):
        if doc.pseudo:
            raise ValueError("additional pseudo-element")
        doc.pseudo = dict(declarations(m[2]))
        return ""

    css = re.sub(r"(\.flexbox::before|::-webkit-scrollbar-track,\s*::-webkit-scrollbar-thumb,"
                 r"\s*::-webkit-scrollbar)\s*\{([^{}]+)\}", pseudo, css)
    doc.styles = [re.sub(r"\s*>\s*", " > ", css)]
    if doc.ahem or doc.headings:
        raise ValueError("unexpected scroll heading or font")
    if doc.helper is None:
        cascade(doc, 16)
    return doc


def read(path, row):
    url, = row["urls"]
    (ref, op), = row["references"]
    if (op != "==" or url != "/css/css-flexbox/" + path.name or any(v["metadata"] for v in row["variants"])
            or ref not in {url[:-5] + "-ref.html", "/css/css-flexbox/reference/" + path.stem + "-ref.html",
                           "/css/reference/ref-filled-green-100px-square.xht"}):
        raise ValueError("unexpected scroll reference")
    test = _read(path, url)
    control = _read(test.base / ref.lstrip("/"), ref)
    if (test.refs != row["references"] or control.refs or test.caption != control.caption
            or test.helper != control.helper or control.pseudo or test.helper is None and control.scripts):
        raise ValueError("different captions, references or scripts")
    return test, control, ref
