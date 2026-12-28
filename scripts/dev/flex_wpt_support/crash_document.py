"""Read inert HTML fragments used by document-level crash programs."""
from html.parser import HTMLParser
import re

from .position_source import declarations


class Document(HTMLParser):
    """No script execution, navigation, external resources or implicit JS values."""

    def __init__(self, path, *, quirks=False):
        super().__init__()
        self.stack, self.styles, self.scripts = [], [], []
        self.tags, self.text, self.section = [], {}, ""
        self.doctype = False
        self.feed(path.read_text(encoding="utf-8-sig"))
        self.close()
        if self.section or self.doctype == quirks or self.stack not in ([], ["body"], ["pre"]):
            raise ValueError("incomplete crash document or unexpected document mode")

    def handle_decl(self, decl):
        if self.doctype or decl.lower() != "doctype html":
            raise ValueError("expected HTML doctype")
        self.doctype = True

    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if len(data) != len(attrs) or self.section:
            raise ValueError("duplicate attributes or nested section")
        if tag == "link" and data.get("rel") in ("author", "help"):
            return
        if tag == "meta" and not data.keys() - {"name", "content", "charset"}:
            return
        if tag in ("title", "script", "style") and not attrs:
            self.section = tag
            return
        if tag not in ("html", "body", "frameset", "div", "a", "img", "pre", "video"):
            raise ValueError("unexpected document node: " + tag)
        self.tags.append((tag, data, tuple(self.stack)))
        if tag != "img":
            self.stack.append(tag)

    def handle_endtag(self, tag):
        if tag == self.section:
            self.section = ""
        elif self.section or not self.stack or self.stack.pop() != tag:
            raise ValueError("unmatched closing tag")

    def handle_data(self, data):
        if self.section == "style":
            self.styles.append(data)
        elif self.section == "script":
            self.scripts.append(data)
        elif not self.section and data.strip():
            key = tuple(self.stack)
            if key in self.text:
                raise ValueError("mixed document text")
            self.text[key] = data

    def rules(self):
        if not self.styles:
            return {}
        css, = self.styles
        result = {}
        while css.strip():
            rule = re.match(r"\s*([^{}]+)\{([^{}]*)\}", css)
            if not rule or rule[1].strip() in result:
                raise ValueError("unsupported document rule")
            result[rule[1].strip()] = dict(declarations(rule[2]))
            css = css[rule.end():]
        return result

    def script(self):
        source, = self.scripts
        return re.sub(r"//[^\n]*", "", source).strip()


def program(name, tokens, trace):
    return dict(kind="crash", name=name, comparison="native-document-events",
                requests=[" ".join(str(t) for t in tokens)], expected=[" ".join(trace)])
