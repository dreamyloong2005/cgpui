"""Admit inert, paired reftest headings without discarding diagram styles."""
import re

from .fixtures import Fixture

# Ahem's WPT sheet only registers the font. Like a <link> to /fonts/ahem.css,
# measurements come from the native Ahem host, never a browser font request.
_AHEM = re.compile(r"""\A\s*@import\s+(["'])/fonts/ahem\.css\1\s*;""")
_RESET = re.compile(r"(?<![\w-])(?:html\s*,\s*body|body\s*,\s*html)\s*(?=\{)", re.I)
_FONT = re.compile(r":root\s*\{\s*font\s*:\s*\d+px\s*/\s*1\s+Ahem\s*;?\s*\}", re.I)
# The cascade iframe has a verified 800px viewport. Only these flat
# screen-width conditions on explicit tracks/areas are layout-independent.
_TRACK_QUERY = re.compile(
    r"@media\s+screen\s+and\s*\(\s*min-width\s*:\s*\d+px\s*\)\s*\{\s*"
    r"\.[A-Za-z][\w-]*\s*\{\s*(?:grid-template-(?:columns|areas)\s*:[^;{}@]+;\s*)+\}\s*\}", re.I)
_DOCUMENT = re.compile(r"@(?:import|media|page|container|supports|scope|layer|document)\b"
                       r"|(?:^|[,{}])\s*(?:html|:root)\b", re.I | re.M)


class DiagramFixture(Fixture):
    _top_space = False

    def handle_data(self, data):
        if data and not self.stack and not self.special:
            self._top_space = True
        super().handle_data(data)

    def handle_starttag(self, tag, attrs):
        # HTML's "in body" rules close a paragraph before a div. Restrict
        # this to a top-level caption with all inline children closed;
        # reconstructing an active formatting element needs an HTML parser.
        if (tag == "div" and self.path.suffix == ".html" and len(self.stack) == 1
                and self.nodes[self.stack[0]]["tag"] == "p"):
            self.handle_endtag("p")
        data = dict(attrs)
        if tag == "style" or (tag == "link" and data.get("rel") == "stylesheet"):
            if ("media" in data or "disabled" in data or
                    data.get("type", "text/css").lower() != "text/css"):
                raise ValueError("unsupported conditional stylesheet")
        super().handle_starttag(tag, attrs)
        if tag in ("div", "article") and self.nodes[-1]["parent"] == -1:
            self.nodes[-1]["space_before"] = self._top_space
            self._top_space = False
        if tag == "br" and "clear" in data:
            self.nodes[-1]["attrs"]["clear"] = data["clear"] or ""

    def close(self):
        super().close()
        # EOF cannot introduce any further siblings. A lone unclosed
        # outer div already has the exact parent/child links HTML produces.
        # Keep scripts, mixed loose text, ambiguous nesting and XML strict.
        if (self.path.suffix == ".html" and not self.executable and not self.special
                and not self.loose_text and len(self.stack) == 1
                and self.nodes[self.stack[0]]["tag"] == "div"):
            self.handle_endtag("div")


def stylesheet(parts):
    css = "\n".join(parts).replace("<![CDATA[", "").replace("]]>", "")
    css = _AHEM.sub("", css)
    # Only rewrite the *validation* copy. The cascade and viewport.origin
    # must see both document elements, including fonts, margins and padding.
    selectors = re.sub(r"/\*.*?\*/", "", css, flags=re.S)
    selectors = _RESET.sub("body", selectors)
    selectors = _FONT.sub("body{}", selectors)
    selectors = _TRACK_QUERY.sub("", selectors)
    if _DOCUMENT.search(selectors):
        raise ValueError("unsupported document or conditional styles")
    return css


def check_paragraph(node, style):
    """Check a caption before the caller compares the full pair of computed styles."""
    tag = node["tag"]
    fields = {"font-weight", "font-style", "display", "margin-top", "margin-bottom", "selected"}
    if tag not in {"p", "strong", "b", "em", "i", "span"}:
        raise ValueError("unsupported explanatory paragraph")
    if tag == "p" and style.get("display", "block") != "block":
        raise ValueError("unsupported paragraph display")
    for key in ("margin-top", "margin-bottom"):
        if not re.fullmatch(r"\d+(?:\.\d+)?px", style.get(key, "0px")):
            raise ValueError("unsupported explanatory paragraph margins")
    if not style.keys() - fields:
        return
    # New forms are plain, normal-flow headings only. Never discard a
    # positioned, floated, decorated, clipped or margin-overlapping box.
    if (tag != "p" or node["parent"] != -1 or node.get("offsets")
            or not node["text"].strip()
            or style.keys() - fields - {"font-family", "font-size", "line-height"}):
        raise ValueError("unsupported explanatory paragraph")
    if (style.get("font-family") != "monospace"
            or style.get("font-size", "16px") != style.get("line-height")
            or not re.fullmatch(r"\d+px", style.get("line-height", ""))):
        raise ValueError("unsupported explanatory paragraph font")


def caption(nodes, styles):
    # Only exclude identical explanatory paragraphs (including emphasis,
    # order of mixed text and spans, and computed styles).
    header = []
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        if node["parent"] == -1 and node["tag"] != "p":
            return header, i
        check_paragraph(node, style)
        bounds = [0, *node.get("offsets", ()), len(node["text"])]
        parts = [re.sub(r"[ \t\n\r\f]+", " ", node["text"][a:b]) for a, b in zip(bounds, bounds[1:])]
        header.append((node["parent"], node["tag"], parts, style))
    raise ValueError("missing diagram")
