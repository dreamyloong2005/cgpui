"""Inert div fixtures: preserve anonymous text runs, script order, and CSS selectors."""
from html.parser import HTMLParser
import re


def _node(attrs):
    return dict(attrs=attrs, children=[], text="")


class CrashSource(HTMLParser):
    def __init__(self, path):
        super().__init__()
        self.roots, self.stack, self.css, self.scripts = [], [], [], []
        self.section = None
        self.assets = path.parent
        self.feed(path.read_text(encoding="utf-8-sig"))
        self.close()
        if self.stack or self.section or not self.roots:
            raise ValueError("incomplete crash fixture")

    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if self.section == "p" and tag == "a" and data.keys() == {"href"}:
            return
        if self.section or len(attrs) != len(data) or None in data.values():
            raise ValueError("unexpected markup in crash fixture")
        if tag == "div" and not data.keys() - {"class", "style", "id"}:
            node = _node(data)
            if self.stack:
                parent = self.stack[-1]
                if parent["text"].strip():
                    raise ValueError("nontrailing text in crash fixture")
                parent["text"] = ""
                parent["children"].append(node)
            else:
                self.roots.append(node)
            self.stack.append(node)
        elif tag in {"style", "title", "p", "script"} and not attrs and not self.stack:
            self.section = tag
        elif tag == "link" and data == {"rel": "stylesheet", "href": "support/flexbox.css"}:
            rules = (self.assets / data["href"]).read_text(encoding="utf-8")
            rule, = re.findall(r"\.inline-flexbox\s*\{[^}]*\}", rules)
            self.css.append(rule)
        elif (tag in {"html", "head", "body"} and not data or
              tag == "meta" and not data.keys() - {"name", "content", "charset"} or
              tag == "link" and data.get("rel") in {"author", "help", "issue", "assert"}):
            pass
        else:
            raise ValueError("unexpected crash element: " + tag)

    def handle_endtag(self, tag):
        if tag == self.section:
            self.section = None
        elif tag == "div" and self.stack:
            self.stack.pop()
        elif tag not in {"html", "head", "body", "a", "link", "meta"}:
            raise ValueError("unexpected closing element: " + tag)

    def handle_data(self, text):
        if self.section == "style":
            self.css.append(text)
        elif self.section == "script":
            self.scripts.append(text)
        elif self.stack:
            self.stack[-1]["text"] += text
        elif not self.section and text.strip():
            raise ValueError("non-diagram text in crash fixture")


def _props(source):
    for declaration in source.split(";"):
        if declaration.strip():
            k, v = declaration.split(":", 1)
            yield k.strip(), v.strip()


def styles(source):
    rules = []
    for sheet in source.css:
        sheet = sheet.strip()
        while sheet:
            rule = re.match(r"(\*|div|\.[\w-]+)(?:\s*>\s*(\*|:first-child|:last-child))?\s*\{([^}]*)\}\s*", sheet)
            if not rule:
                raise ValueError("unsupported crash selector")
            rules.append((rule[1], rule[2], dict(_props(rule[3]))))
            sheet = sheet[rule.end():]
    # For the universal collapse test, the HTML parser creates html/body
    # boxes around the explicit div. They are both flex formatting contexts.
    if any(base == "*" for base, _, _ in rules):
        document, body = _node({}), _node({})
        body["children"] = source.roots
        document["children"] = [body]
        source.roots = [document]

    def visit(node, parent=None, index=0):
        style = {}
        for base, edge, props in rules:
            target = parent if edge else node
            if not target or base not in {"*", "div", "." + target["attrs"].get("class", "")}:
                continue
            if edge == ":first-child" and index or edge == ":last-child" and index != len(parent["children"]) - 1:
                continue
            style.update(props)
        style.update(_props(node["attrs"].get("style", "")))
        node["style"] = style
        for i, child in enumerate(node["children"]):
            visit(child, node, i)

    for root in source.roots:
        visit(root)


def removal(source):
    script, = source.scripts
    program = " ".join(re.sub(r"//[^\n]*", "", script).split())
    nodes = {}

    def index(node, parent=None):
        if "id" in node["attrs"]:
            nodes[node["attrs"]["id"]] = (node, parent)
        for child in node["children"]:
            index(child, node)

    root, = source.roots
    index(root)
    while lookup := re.match(r"""var (\w+) = document\.getElementById\((['"])(\w+)\2\); """, program):
        if lookup[1] != lookup[3] or lookup[1] not in nodes:
            raise ValueError("unexpected child-removal binding")
        program = program[lookup.end():]
    if program == "inner.parentNode.removeChild(inner);":
        victim, parent = nodes["inner"]
    elif program == "outer.offsetHeight; middle.removeChild(inner);":
        victim, parent = nodes["inner"]
        if nodes["outer"][0] is not root or nodes["middle"][0] is not parent:
            raise ValueError("wrong forced-layout or removal target")
    else:
        raise ValueError("unrecognized crash mutation")
    parent["remove"] = parent["children"].index(victim)
