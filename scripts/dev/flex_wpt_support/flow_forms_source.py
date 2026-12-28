"""Parse inert form-control pairs and their author styles, with no browser layout."""
from .flows_source import Panel, cascade

_TAGS = {"input", "textarea", "select", "option", "fieldset", "legend", "div"}


class Controls(Panel):
    def handle_starttag(self, tag, attrs):
        if tag not in _TAGS:
            return super().handle_starttag(tag, attrs)
        data = dict(attrs)
        if (len(data) != len(attrs) or data.keys() - {"type", "class", "style", "multiple"} or
                any(v is None for k, v in attrs if k != "multiple")):
            raise ValueError("unexpected control attributes")
        if "multiple" in data and (tag != "select" or data["multiple"] is not None):
            raise ValueError("unexpected multiple select")
        if "type" in data and tag not in ("input", "div"):
            raise ValueError("unexpected type attribute")
        super().handle_starttag("div", [])
        self.stack[-1].update(tag=tag, attrs=data)
        if tag == "input":
            self.stack.pop()

    def handle_endtag(self, tag):
        if tag in _TAGS:
            if not self.stack or self.stack[-1]["tag"] != tag:
                raise ValueError("unbalanced form controls")
            self.stack.pop()
            self.separator = False
        else:
            super().handle_endtag(tag)

    def handle_data(self, data):
        if self.stack and not self.section and data.strip() and self.stack[-1]["tag"] in ("div", "fieldset"):
            node = self.stack[-1]
            if "content" in node or not data.strip().isalpha():
                raise ValueError("unexpected form text")
            node["content"] = data.strip()
        else:
            super().handle_data(data)

    def close(self):
        super().close()
        # The final column's empty inner div consumes its only end tag;
        # HTML implicitly closes the containing div at EOF.
        if (len(self.stack) == 1 and self.stack[0]["tag"] == "div" and
                self.url.rsplit("/", 1)[-1] in {"stretch-input-in-column.html", "stretch-input-in-column-ref.html"}):
            self.stack.pop()


def documents(path, row):
    (ref, relation), = row["references"]
    url, = row["urls"]
    prefix = "/css/css-flexbox/"
    if (url != prefix + path.name or any(v["metadata"] for v in row["variants"]) or relation != "=="
            or ref not in {prefix + path.stem + "-ref.html", prefix + "reference/" + path.stem + "-ref.html"}):
        raise ValueError("unexpected control URL")
    source = Controls(path, url)
    target = Controls(source.base / ref.lstrip("/"), ref)
    if source.refs != row["references"] or target.refs or source.caption != target.caption:
        raise ValueError("different controls or captions")
    for doc in (source, target):
        if doc.scripts or doc.ahem or doc.headings:
            raise ValueError("dynamic or non-default form content")
        cascade(doc, 16)
    if source.available != target.available:
        raise ValueError("different containing blocks")
    return source, target, ref
