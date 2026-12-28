"""Read the visual WPT panels without running code or asking a browser for layout."""
import re
from urllib.parse import urljoin

from .flows_source import Panel, cascade
from .geometry_text import text_fields
from .position_style import dimensions
from .reference_blocks import BODY_WIDTH
from .reference_labels import defaults


class Visual(Panel):
    link = False

    def handle_starttag(self, tag, attrs):
        if tag == "div" and self.section == "p" and not self.strong:
            self.section = None  # ordinary HTML block starts implicitly close the caption
        data = dict(attrs)
        if tag == "br" and not attrs and self.section == "p":
            self.caption.append(" ")
        elif tag == "a" and self.stack and attrs == [("href", "#")] and not self.link:
            self.link = True
            self.stack[-1]["underline"] = True
        elif (tag == "link" and data.keys() == {"rel", "href"} and data["rel"] == "stylesheet"
              and urljoin(self.url, data["href"]) == "/css/css-flexbox/support/test-style.css"):
            self.styles.append((self.base / "css/css-flexbox/support/test-style.css").read_text(encoding="utf-8"))
        else:
            super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "a" and self.link:
            self.link = False
        else:
            super().handle_endtag(tag)

    def handle_data(self, data):
        if self.stack and self.stack[-1]["tag"] == "p" and re.fullmatch(r"[A-Za-z]+,", data):
            self.stack[-1]["text"] = data
        else:
            super().handle_data(data)


def item(node, face, em, probes):
    style = dict(node["style"])
    if node["children"] or node["tag"] not in ("span", "div", "p"):
        raise ValueError("visual item is not atomic")
    label = node.get("text", "")
    font = style.pop("font-size", f"{em}px")
    text = text_fields(dict(text=label, default_family=face), {"font-size": font})
    meta = dict(label=label, background=style.pop("background", style.pop("background-color", None)),
                text_align=style.pop("text-align", "start"), font_size=font)
    if node.get("underline"):
        meta.update(baseline_probe=len(probes), decoration="underline")
        probes.append(dict(measure_text=True, measure_baseline=True, **text))
    box, _ = dimensions(style, child=True)
    return dict(box, **text), meta


def panels(path, row, browser):
    url, = row["urls"]
    if url != "/css/css-flexbox/" + path.name or row["references"]:
        raise ValueError("unexpected visual URL or reference")
    doc = Visual(path, url)
    if doc.refs or doc.scripts or doc.link or not doc.caption or doc.headings:
        raise ValueError("expected a static visual panel")
    face, em = defaults(browser)
    cascade(doc, em)
    boxes, probes, descriptions = [], [], []
    for node in doc.roots:
        style = dict(node["style"])
        if node["tag"] != "div" or style.get("display") != "flex" or not node["children"]:
            raise ValueError("expected a Flex panel")
        background = style.pop("background", style.pop("background-color", None))
        box, _ = dimensions(style)
        if style.get("float") == "left":
            box["shrink_to_fit"] = True
        elif "width" not in box:
            box["available_width"] = BODY_WIDTH
        children, labels = zip(*[item(n, face, em, probes) for n in node["children"]])
        boxes.append(dict(box, children=list(children)))
        descriptions.append(dict(background=background, border=style.get("border"), items=list(labels),
                                 axis="y" if style.get("flex-direction", "").startswith("column") else "x"))
    return boxes + probes, descriptions
