"""Empty embedded documents and empty primary framesets, including dynamic insertion."""
import re

from .crash_document import Document, program
from .position_source import declarations
from .position_style import px

FRAMES = {"frame-flex-item-crash.html", "frameset-crash.html", "inline-flex-frameset-main-axis-crash.html"}


def collect(path, name):
    doc = Document(path)
    (parent, attrs, ancestors), *children = doc.tags
    if ancestors or doc.text:
        raise ValueError("unexpected frame document")
    props = dict(declarations(attrs.pop("style")))
    if props.keys() != {"display"} or props["display"] not in ("flex", "inline-flex"):
        raise ValueError("missing flex parent")
    if parent == "html" and not attrs and children == [("frameset", {}, ("html",))] and not doc.scripts:
        kind, operation = "frameset", "initial"
    else:
        if children or parent not in ("body", "div"):
            raise ValueError("unexpected frame children")
        owner = "document.body" if parent == "body" else attrs.pop("id")
        match = re.fullmatch(r"([\w.]+)\.appendChild\(document\.createElement\((['\"])(frame|frameset)\2\)\);",
                             doc.script())
        if attrs or not match or match[1] != owner:
            raise ValueError("unsupported frame insertion")
        kind, operation = match[3], "append"
    sheet = doc.rules()
    edge = []
    if sheet:
        (selector, rules), = sheet.items()
        if selector != kind:
            raise ValueError("different frame style target")
        if rules.keys() == {"padding"}:
            edge = ["padding", px(rules["padding"])]
        elif rules.keys() == {"border-right"}:
            width, stroke, color = rules["border-right"].split()
            if (stroke, color) != ("solid", "red"):
                raise ValueError("unsupported frame border")
            edge = ["border-right", px(width)]
        else:
            raise ValueError("unmodeled frame declaration")
    # WPT viewport, not the resulting element geometry. The default body
    # has two horizontal margins of 8px; a frameset document has none.
    css = ("display:" + props["display"]).encode().hex()
    context = [800 if parent == "html" else 784, -1, "@frames", 800, 600]
    return program(name, [*context, css, operation, kind, *(edge or ["none", 0])],
                   [operation, kind, "layout", "viewport" if kind == "frameset" else "blank-document"])
