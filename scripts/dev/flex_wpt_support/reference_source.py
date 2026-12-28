"""Read inert caption + div diagrams. Unknown content invalidates the whole pair."""
from html.parser import HTMLParser
import re
from urllib.parse import urljoin


def local_pair(path, row, ref, reader, *, folder=None):
    """Read both inert diagrams from the same pinned Flexbox directory."""
    url, = row["urls"]
    prefix = "/css/css-flexbox/"
    controls = prefix + ("reference/" if folder == "reference" else "")
    if (url != prefix + path.name or not ref.startswith(controls) or not re.fullmatch(r"[\w.-]+\.x?html", ref[len(controls):])
            or any(v["metadata"] for v in row["variants"])):
        raise ValueError("unexpected local URL, reference or variant")
    test = reader(path, url)
    if test.refs != row["references"] or test.refs != [[ref, "=="]]:
        raise ValueError("mismatched match reference")
    control = reader(path.parent / ref[len(prefix):], ref)
    if control.refs:
        raise ValueError("unexpected reference chain")
    return test, control


class Diagram(HTMLParser):
    def __init__(self, path, url):
        super().__init__()
        self.url = url
        self.caption = []
        self.styles, self.roots, self.refs = [], [], []
        self.separator = False
        self.stack = []
        self.section = None
        self.strong = False
        self.feed(path.read_text(encoding="utf-8-sig"))
        self.close()
        if self.stack or self.section or self.strong or not self.roots:
            raise ValueError("incomplete diagram")

    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if self.section == "p" and tag == "strong" and not attrs and not self.strong:
            self.strong = True
            self.caption.append("<strong>")
            return
        if self.section or (self.stack and tag != "div") or len(data) != len(attrs):
            raise ValueError("unexpected nested markup")
        if tag == "link" and data.get("rel") in ("author", "help", "reviewer"):
            return
        if tag == "link" and data.get("rel") == "match" and data.keys() == {"rel", "href"}:
            self.refs.append([urljoin(self.url, data["href"]), "=="])
        elif tag == "meta" and "http-equiv" not in data:
            return
        elif tag in ("html", "head", "body") and not data.keys() - {"xmlns"}:
            return
        elif tag == "style" and (not data or data == {"type": "text/css"}):
            self.section = tag
        elif tag in ("title", "p") and not data:
            if tag == "p" and (self.caption or self.roots):
                raise ValueError("unexpected caption position")
            self.section = tag
        elif tag == "div" and not data.keys() - {"id", "class", "style"}:
            if None in data.values():
                raise ValueError("malformed diagram")
            node = dict(attrs=data, children=[], separator=self.separator)
            self.separator = False
            siblings = self.stack[-1]["children"] if self.stack else self.roots
            siblings.append(node)
            self.stack.append(node)
        else:
            raise ValueError(f"unsupported diagram tag: {tag}")

    def handle_startendtag(self, tag, attrs):
        if tag not in ("meta", "link"):
            raise ValueError("unexpected self-closing diagram element")
        self.handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "strong" and self.strong:
            self.strong = False
            self.caption.append("</strong>")
        elif tag == self.section and not self.strong:
            self.section = None
        elif tag == "div" and self.stack:
            self.stack.pop()
            self.separator = False
        elif tag not in ("html", "head", "body"):
            raise ValueError("unexpected closing tag")

    def handle_data(self, data):
        if self.section == "style":
            style = data.strip()
            if self.url.endswith(".xht") and style.startswith("<![CDATA[") and style.endswith("]]>"):
                style = style[9:-3]
            self.styles.append(style)
        elif self.section == "p":
            self.caption.append(re.sub(r"[\t\n\r\f ]+", " ", data))
        elif self.section != "title" and data.strip("\t\n\r\f "):
            raise ValueError("text outside caption")
        elif self.section is None and data:
            self.separator = True
