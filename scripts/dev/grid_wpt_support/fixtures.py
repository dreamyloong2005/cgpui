"""Read a restricted, inert HTML tree for WPT check-layout fixtures."""
from html.parser import HTMLParser
from urllib.parse import urljoin

TAGS = set("div span p section article main aside header footer b i strong em br pre h1 h2 h3 canvas".split())
# Inert unknown elements used as CSS selectors by the Grid tests. Preserve
# their own tag name and UA display, never lower them to block-level divs.
INERT_TAGS = {"grid", "grid-lanes", "grid-lanes-track", "item", "subgrid", "x", "y", "z", "c", "d", "e", "f", "n"}
TAGS.update(INERT_TAGS)
VOID = {"br", "meta", "link", "img", "input", "hr", "wbr", "source", "col"}
SHEETS = {"/css/support/" + name + ".css" for name in
          ["grid", "alignment", "height-keyword-classes", "width-keyword-classes"]}
SHEETS.add("/css/css-grid/grid-items/support/grid-items-relative-positioned-containing-block.css")


class Fixture(HTMLParser):
    tags = TAGS

    def __init__(self, path, grid):
        super().__init__()
        self.path = path
        self.grid = grid
        self.css, self.scripts, self.stack, self.nodes = [], [], [], []
        self.special = ""
        self.changes = False
        self.executable = False
        self.loose_text = False
        self.document_attrs = {}
        self.feed(path.read_text(encoding="utf-8-sig"))
        self.close()

    def sheet(self, href):
        link = urljoin("/css/css-grid/" + self.path.relative_to(self.grid).as_posix(), href)
        if link == "/fonts/ahem.css":
            return  # fixed advances are handled in the native test
        if link not in SHEETS and link != "/css/css-grid/abspos/support/positioned-grid-descendants.css":
            raise ValueError(f"unsupported external stylesheet: {link}")
        self.css.append((self.grid.parents[1] / link[1:]).read_text(encoding="utf-8"))

    def replaced(self, tag, data, safe):
        from . import images
        return images.replaced(self, tag, data, safe)

    def handle_starttag(self, tag, attrs):
        data = {k: v or "" for k, v in attrs}
        if tag == "script" or any(k.startswith("on") for k in data):
            self.executable = True
        if tag == "link" and data.get("rel") == "stylesheet":
            self.sheet(data["href"])
        if tag in ("script", "style", "title"):
            self.special = tag
            src = data.get("src", "")
            if src == "support/style-change.js":
                self.changes = True
            elif src and src not in ("/resources/testharness.js", "/resources/testharnessreport.js",
                                     "/resources/check-layout-th.js"):
                raise ValueError("unsupported external script: " + src)
        if tag in ("body", "html"):
            self.document_attrs[tag] = data
            return
        if tag in ("head", "script", "style", "title", "link", "meta"):
            return
        if tag not in self.tags and tag != "img":
            raise ValueError("unsupported tag: " + tag)
        safe = {k: v for k, v in data.items()
                if k in ("class", "contenteditable", "id", "style", "dir", "hidden") or k.startswith("data-")}
        parent = self.stack[-1] if self.stack else -1
        if parent >= 0:
            current = self.nodes[parent]
            current.setdefault("offsets", []).append(len(current["text"]))
        if tag == "br" and parent >= 0:
            self.nodes[parent]["text"] += "\0"
        self.nodes.append(dict(tag=tag, parent=parent, attrs=safe, text="", line=self.getpos()[0]))
        if tag in ("img", "canvas"):
            self.nodes[-1]["image"] = self.replaced(tag, data, safe)
        if tag not in VOID:
            self.stack.append(len(self.nodes) - 1)

    def handle_endtag(self, tag):
        if tag == self.special:
            self.special = ""
        elif tag in self.tags and tag not in VOID:
            # HTML "in body": ignore a stray </div> when there is no div
            # in scope. Keep rejecting implicit closure of open elements.
            if tag == "div" and not self.stack and not self.special and "body" in self.document_attrs:
                return
            if not self.stack or self.nodes[self.stack[-1]]["tag"] != tag:
                raise ValueError("implicit HTML end tags need a browser parser")
            self.stack.pop()

    def handle_comment(self, data):
        if self.stack:
            self.nodes[self.stack[-1]]["has_comment"] = True

    def handle_data(self, data):
        if self.special == "style":
            self.css.append(data)
        elif self.special == "script":
            self.scripts.append(data)
        elif not self.special and self.stack:
            self.nodes[self.stack[-1]]["text"] += data
        elif not self.special and data.strip():
            self.loose_text = True

    def stages(self):
        if self.changes:
            from .style_changes import stages
            return stages(self.path, self.nodes)
        from .layout_phases import stages
        handlers = [a["onload"] for a in self.document_attrs.values() if "onload" in a]
        return stages([*self.scripts, *handlers], self.nodes)
