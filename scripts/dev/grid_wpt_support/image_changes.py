"""Extract a single literal img.src mutation from a retained Grid tree."""
import re
from urllib.parse import unquote

from . import backdrop, diagram, images, pixels, reference
from .reftest_header import DiagramFixture, caption, stylesheet

NAMES = {"img-src-changes.html", "grid-with-dynamic-img.html", "grid-items/grid-auto-margin-and-replaced-item-001.html"}
_PNG = re.compile(r'\s*document\.body\.offsetHeight;\s*document\.querySelector\("img"\)\.src\s*=\s*'
                  r'"([\w/-]+\.png)";\s*')
_SVG = re.compile(r"\s*document\.body\.offsetTop;\s*document\.getElementById\('target'\)\.src\s*=\s*"
                  r"'(data:image/svg\+xml;utf8,[^'\\\n]+)';\s*")
_LOAD = re.compile(r'\s*function loadImage\(\) \{\s*//[ -~]*\n\s*replaced\.src\s*=\s*'
                   r'"(data:image/svg\+xml,[^"\\\n]+)";\s*\}\s*')
_RECT = re.compile(r'<svg width="([1-9]\d{0,2})" height="([1-9]\d{0,2})" xmlns="http://www.w3.org/2000/svg">'
                   r'<rect width="100%" height="100%" fill="green"></rect></svg>')
_VIEW = re.compile(r"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 ([1-9]\d{0,2}) ([1-9]\d{0,2})' "
                   r"width='\1' height='\2'><rect width='100%' height='100%' fill='green'/></svg>")


class Pending(DiagramFixture):
    script_count = 0
    onload = False

    def replaced(self, tag, data, safe):
        if tag != "img" or data.keys() - {"style", "class", "id", "src"} or data.get("src"):
            raise ValueError("expected unloaded image without a source")
        return {}

    def handle_starttag(self, tag, attrs):
        if (self.script_count or len(dict(attrs)) != len(attrs) or
                tag in ("body", "html") and tag in self.document_attrs):
            raise ValueError("ambiguous image load document")
        if any(k.startswith("on") for k, _ in attrs):
            if tag != "body" or attrs != [("onload", "loadImage()")]:
                raise ValueError("unexpected image loading event")
            self.onload = True
        if tag == "script":
            if attrs or self.stack:
                raise ValueError("expected a single inline image load script")
            self.script_count += 1
        super().handle_starttag(tag, attrs)


def _svg(url):
    # A solid rectangle covers the whole viewport, with no external
    # resources or other elements. Never fetch a URL or run an SVG parser.
    markup = unquote(url.split(",", 1)[1], errors="strict")
    match = _RECT.fullmatch(markup) or _VIEW.fullmatch(markup)
    if not match:
        raise ValueError("unsupported SVG image content")
    return dict(image_width=int(match[1]), image_height=int(match[2]), image_r=0, image_g=128, image_b=0)


def source(path, grid):
    doc = Pending(path, grid)
    nodes = doc.nodes
    if (doc.loose_text or doc.stack or doc.special or len(doc.scripts) != 1 or
            [n["tag"] for n in nodes].count("img") != 1 or nodes[-1]["tag"] != "img" or
            any(attrs and attrs != {"onload": "loadImage()"} for attrs in doc.document_attrs.values())):
        raise ValueError("expected a single image source change")
    script, = doc.scripts
    css = stylesheet(doc.css)
    if re.search(r"\bsrc\b|\burl\s*\(", css, re.I):
        raise ValueError("source-sensitive image cascade")
    target = nodes[-1]
    if not doc.onload and (match := _PNG.fullmatch(script)):
        target["image"] = images.load(doc, match[1])
    elif match := (_LOAD if doc.onload else _SVG).fullmatch(script):
        key = "replaced" if doc.onload else "target"
        if [i for i, node in enumerate(nodes) if node["attrs"].get("id") == key] != [len(nodes)-1]:
            raise ValueError("missing or ambiguous image target")
        target["image"] = _svg(match[1])
    else:
        raise ValueError("unsupported image load program")
    return dict(selector="*", nodes=nodes, css=css, images={}, check_wrapper=True, image_change=True)


def request(test, styles, ref, ref_styles, name, flush):
    header, i = caption(test, styles)
    ref_header, j = caption(ref, ref_styles)
    if flush is not False or header != ref_header or not i or not j:
        raise ValueError("different image load headings or document margins")
    nodes = backdrop._slice(test, i, len(test), 0)
    css = styles[i:]
    auto = {"margin-" + side: "auto" for side in reference.SIDES}
    if (len(nodes) not in (2, 3, 4) or css[0].get("display") != "grid" or
            css[0].keys() - {"display", "width", "selected"} or nodes[-1]["tag"] != "img" or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE) for n in nodes[:-1]) or
            css[-1].keys() - {"width", "height", "max-width", "max-height", "selected", "overflow-x", "overflow-y"} or
            nodes[-1]["parent"] != len(nodes)-2 or
            len(nodes) > 2 and (nodes[-2]["parent"] != 0 or css[-2] != dict(auto, display="grid", selected=True))):
        raise ValueError("expected a single dynamic image Grid")
    if len(nodes) == 4:
        backdrop.check_block(nodes[1], css[1], 0, {"left", "right", "z-index", *auto})
        if not (auto | {"left": "0px", "right": "0px", "z-index": "-1"}).items() <= css[1].items():
            raise ValueError("unexpected image backdrop positioning")
    # Preserve the negative z-index sibling and viewport insets. The
    # native Grid must hide the entire red backdrop with the new image.
    result = diagram.request(nodes, css, 0, containing={"viewport_cb": True})
    if j == len(ref)-1 and ref[j]["tag"] == "div":
        expected = reference.rectangles(ref, ref_styles)
    elif (j == len(ref)-2 and ref[j]["tag"] == "div" and ref[-1]["tag"] == "img" and
          ref[-1]["parent"] == j and not ref[j]["text"].strip(reference.SPACE) and
          ref_styles[j] == {"selected": True} and all(ref_styles[-1].get(k) == v for k, v in auto.items())):
        style = {k: v for k, v in ref_styles[-1].items() if k not in auto}
        if "image_r" not in ref[-1]["image"] or "display" in style:
            raise ValueError("expected opaque centered block image")
        expected = images.reference(ref[-1], style)
        expected[0][0] = max(0, (784 - expected[0][2]) / 2)
    else:
        raise ValueError("unsupported image source reference")
    if not pixels.compare([], expected)["differing_pixels"]:
        raise ValueError("blank image load reference")
    return dict(result, property="image-src", reference=name, expected_rectangles=expected)
