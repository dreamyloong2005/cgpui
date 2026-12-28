"""Inert sources for fixed-size flex static-position and alignment panels."""
import re

from .reference_source import Diagram


class Source(Diagram):
    def __init__(self, path, url):
        self.scripts = []
        super().__init__(path, url)

    def handle_starttag(self, tag, attrs):
        if tag == "script" and not attrs and self.section is None and not self.stack:
            self.section = tag
            return
        if tag == "link" and dict(attrs).get("rel") == "bookmark":
            return
        if tag == "br" and not attrs and len(self.stack) == 1:
            self.stack[0]["children"].append(dict(tag="br", attrs={}, children=[]))
            return
        super().handle_starttag("div" if tag == "item" else tag, attrs)
        if tag in ("div", "item"):
            self.stack[-1]["tag"] = tag

    def handle_data(self, data):
        if self.section == "script":
            self.scripts.append(data)
        else:
            super().handle_data(data)

    def handle_endtag(self, tag):
        if tag in ("div", "item") and (not self.stack or tag != self.stack[-1]["tag"]):
            raise ValueError("mismatched positioning diagram tags")
        super().handle_endtag("div" if tag == "item" else tag)

    def close(self):
        super().close()
        # Some HTML tests leave the outermost div open until EOF.
        if len(self.stack) == 1 and self.stack[0]["tag"] == "div" and self.url.endswith(".html"):
            self.stack.pop()


def mutate(test):
    """Accept one style write after a forced layout; never evaluate WPT script."""
    code, = test.scripts
    change = re.fullmatch(r"\s*document\.body\.offsetTop;\s*(\w+)\.style\.alignSelf\s*=\s*'(start|end)';\s*", code)
    if not change:
        raise ValueError("unsupported positioning mutation")
    child, = [c for n in test.roots for c in n["children"] if c["attrs"].get("id") == change[1]]
    if child["style"].get("position") != "absolute":
        raise ValueError("unexpected dynamic positioning target")
    child["style"]["align-self"] = change[2]


def declarations(css):
    for part in css.split(";"):
        if part.strip():
            key, value = part.split(":", 1)
            yield key.strip(), value.strip()


def _rules(styles):
    css = re.sub(r"/\*.*?\*/", " ", "\n".join(styles), flags=re.S).strip()
    while css:
        rule = re.match(r"([^{}]+)\{([^{}]*)\}\s*", css)
        if not rule:
            raise ValueError("unsupported positioned style block")
        selector, props = rule[1].strip(), dict(declarations(rule[2]))
        css = css[rule.end():]
        if selector == "html, body" and props == {
                "color": "black", "background-color": "white", "font": "12.8px/1 monospace",
                "padding": "0", "margin": "0"}:
            continue
        match = re.fullmatch(r"(?:([.#][\w-]+|div)(\s*>\s*|\s+))?([.#][\w-]+|div|item|br|\*)", selector)
        if not match:
            raise ValueError(f"unsupported positioned selector: {selector}")
        parent, relation, child = match.groups()
        keys = (parent or "", child)
        rank = (*[sum(k.startswith(prefix) for k in keys) for prefix in ("#", ".")],
                sum(k in ("div", "item", "br") for k in keys))
        yield rank, parent, relation, child, props


def _matches(node, key):
    attrs = node["attrs"]
    return key in ("*", node["tag"], "#" + attrs.get("id", "")) or (
        key.startswith(".") and key[1:] in attrs.get("class", "").split())


def cascade(diagram):
    rules = sorted(_rules(diagram.styles), key=lambda rule: rule[0])

    def visit(node, ancestors):
        style = {}
        for _, parent, relation, child, props in rules:
            if not _matches(node, child):
                continue
            if parent and not any(_matches(p, parent)
                                  for p in (ancestors[-1:] if ">" in relation else ancestors)):
                continue
            style.update(props)
        style.update(declarations(node["attrs"].get("style", "")))
        node["style"] = style
        for child in node["children"]:
            visit(child, [*ancestors, node])

    for root in diagram.roots:
        visit(root, [])
