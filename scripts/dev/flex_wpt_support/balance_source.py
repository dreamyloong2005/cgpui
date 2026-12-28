"""Read empty-div diagrams, controlled mutations and the checkLayout width program."""
import re
from urllib.parse import urljoin

from grid_wpt_support.fixtures import Fixture


class Source(Fixture):
    def __init__(self, path, url):
        self.url, self.refs, self.helpers = url, [], []
        super().__init__(path, path.parents[1])
        if self.stack or self.special or self.loose_text:
            raise ValueError("unclosed balance diagram or extra text")
        self.caption = []
        self.roots = []
        for node in self.nodes:
            if node["tag"] == "p" and not self.roots and not self.caption and node["parent"] == -1:
                self.caption = [node["text"]]
            elif node["tag"] == "strong" and self.caption and node["parent"] == 0:
                text, = self.caption
                offset, = self.nodes[0]["offsets"]
                self.caption = [text[:offset], "<strong>", node["text"], "</strong>", text[offset:]]
            elif node["tag"] == "span" and not node["text"] and self.roots and node["parent"] >= 0:
                parent = self.nodes[node["parent"]]
                if not any(parent is child for child in self.roots[-1]["children"]):
                    raise ValueError("expected direct inline-block contents of an item")
                parent.setdefault("inline", []).append(node)
            elif node["tag"] != "div" or node["text"].strip():
                raise ValueError("needs nonempty inline content or text shaping")
            elif node["parent"] == -1:
                node["children"] = []
                self.roots.append(node)
            elif self.roots and self.nodes[node["parent"]] is self.roots[-1]:
                self.roots[-1]["children"].append(node)
            else:
                raise ValueError("expected direct div children")
        if not self.roots or not all(n["children"] for n in self.roots):
            raise ValueError("missing balance subject")

    def handle_starttag(self, tag, attrs):
        data = dict(attrs)
        if len(data) != len(attrs) or None in data.values():
            raise ValueError("duplicate or malformed attributes")
        if tag == "link" and data.get("rel") == "match" and data.keys() == {"rel", "href"}:
            self.refs.append([urljoin(self.url, data["href"]), "=="])
        elif tag == "link" and data.get("rel") == "help":
            return
        elif tag == "script" and not data.keys() - {"src"}:
            if "src" in data:
                self.helpers.append(data["src"])
        elif tag == "meta" and not data.keys() - {"name", "content", "charset"}:
            return
        elif tag == "div" and not data.keys() - {"class", "id", "style", "data-expected-width"}:
            pass
        elif tag not in {"p", "strong", "style", "title", "span"} or attrs:
            raise ValueError(f"unsupported balance element: {tag}")
        super().handle_starttag(tag, attrs)

    def validate_program(self, kind):
        widths = [n for n in self.nodes if "data-expected-width" in n["attrs"]]
        if kind == "testharness":
            helpers = ["/resources/" + js + ".js" for js in ("testharness", "testharnessreport", "check-layout-th")]
            root, = self.roots
            if (self.helpers != helpers or self.refs or not widths or root in widths or
                    root["attrs"].get("id") != "flex" or
                    "".join(self.scripts).strip() != "checkLayout('#flex > div');"):
                raise ValueError("expected a complete checkLayout width program")
        elif widths or (self.executable and (kind != "reftest" or self.helpers)):
            raise ValueError("unsupported assertions or external script in balance diagram")


def mutate(source):
    """Recognize one property change or append after forced layout. Never execute JS."""
    root, = source.roots
    script, = source.scripts
    script = re.sub(r"(?m)^\s*//[^\n]*$", "", script).strip()
    mutation = re.fullmatch(
        r"document\.body\.offsetTop;\s*document\.getElementById\('([\w-]+)'\)\.(.+);", script)
    if not mutation:
        raise ValueError("expected one retained-tree mutation after forced layout")
    target, = (node for node in [root, *root["children"]] if node["attrs"].get("id") == mutation[1])
    change = mutation[2]
    if target is root and change == "appendChild(document.createElement('div'))":
        root["children"].append(dict(tag="div", attrs={}))
        cascade(source)  # Reselect children, including changed :last-child.
        return
    assignment = re.fullmatch(r"style\.(flexLineCount|flexWrap|width)\s*=\s*'([^']+)'", change)
    if not assignment:
        raise ValueError("unsupported retained-tree operation")
    prop, value = assignment.groups()
    names = {"flexLineCount": "flex-line-count", "flexWrap": "flex-wrap", "width": "width"}
    valid = {"flexLineCount": r"[1-9]\d*", "flexWrap": "wrap|balance", "width": r"\d+px"}
    if (target is root) == (prop == "width") or not re.fullmatch(valid[prop], value):
        raise ValueError("unsupported retained-tree declaration")
    target["style"][names[prop]] = value


def declarations(css):
    for part in css.split(";"):
        if part.strip():
            key, value = part.split(":", 1)
            yield key.strip(), value.strip()


def cascade(source):
    """The supported selectors are disjoint except for first/last child overrides."""
    body, rules, inline = {}, [], {}
    css = re.sub(r"/\*.*?\*/", " ", "\n".join(source.css), flags=re.S).strip()
    while css:
        rule = re.match(r"([^{}]+)\{([^{}]*)\}\s*", css)
        if not rule:
            raise ValueError("unsupported style rule")
        selector, props = rule[1].strip(), dict(declarations(rule[2]))
        css = css[rule.end():]
        if selector == "body":
            body.update(props)
            continue
        if selector == "span":
            inline.update(props)
            continue
        match = re.fullmatch(r"([#.][\w-]+|div)( > div(?::(first|last)-child)?)?", selector)
        if not match:
            raise ValueError("unsupported balance selector: " + selector)
        rules.append((match[1], bool(match[2]), match[3], props))
    for root in source.roots:
        keys = {"div", "#" + root["attrs"].get("id", ""), "." + root["attrs"].get("class", "")}
        children = root["children"]
        for node in [root, *children]:
            style = {}
            for key, child, edge, props in sorted(rules, key=lambda r: (r[0][0] == "#", bool(r[2]))):
                if key not in keys or child != (node is not root):
                    continue
                if not edge or node is children[0 if edge == "first" else -1]:
                    style.update(props)
            style.update(declarations(node["attrs"].get("style", "")))
            node["style"] = style
            if "inline" in node:
                if (style.get("line-height") != "0" or
                        len(set(node["offsets"])) != 1 or inline.get("display") != "inline-block" or
                        inline.keys() != {"width", "height", "display"}):
                    raise ValueError("expected adjacent fixed inline-blocks and no line strut")
                for span in node["inline"]:
                    span["style"] = inline
    return body
