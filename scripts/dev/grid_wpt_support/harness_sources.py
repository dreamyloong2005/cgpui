"""Restricted, checked DOM and stylesheet subset for standalone Grid CSSOM probes."""
from collections import defaultdict
import re

from .fixtures import Fixture

_RULE = re.compile(r"([^{}]+)\{([^{}]*)}")


def declarations(text):
    result = {}
    for decl in text.split(";"):
        if not decl.strip():
            continue
        key, _, value = (part.strip() for part in decl.partition(":"))
        if (not re.fullmatch("[a-z-]+", key) or key in result or not value or
                any(c in value for c in "{}!:")):
            raise ValueError("unsupported CSS probe declaration")
        result[key] = value
    return result


class Source(Fixture):
    def __init__(self, path, *, onload="", allow_text=False):
        self.ahem = False
        self.programs, self.ids, self.children = [], {}, defaultdict(list)
        super().__init__(path, path.parents[1])
        if self.stack or self.loose_text or self.document_attrs.get("body", {}).get("onload", "") != onload:
            raise ValueError("incomplete or dynamic probe body")
        (self.line, self.code), = self.programs
        rules = []
        for sheet in self.css:
            sheet = re.sub(r"/\*.*?\*/", "", sheet, flags=re.S)
            if _RULE.sub("", sheet).strip():
                raise ValueError("unsupported probe stylesheet")
            for match in _RULE.finditer(sheet):
                style = declarations(match[2])
                for selector in match[1].split(","):
                    selector = selector.strip()
                    if (selector in {"html", "body"} and
                            not style.keys() - {"color", "background-color", "font", "margin", "padding"} and
                            all(style.get(k, "0") == "0" for k in ("margin", "padding"))):
                        continue
                    if re.fullmatch(r"\.grid > :nth-child\(2n(?:\+1)?\)", selector) and set(style) == {"background"}:
                        continue
                    if not re.fullmatch(r"[.#][\w-]+", selector):
                        raise ValueError("unsupported CSS selector")
                    rules.append((selector, style))
        # ID selectors outrank classes. For equal specificity, use source
        # order rather than the order of tokens in the class attribute.
        rules.sort(key=lambda pair: pair[0][0] == "#")
        self.rules = rules  # Retain precedence when a reviewed probe changes className.
        self.styles = []
        for i, node in enumerate(self.nodes):
            attrs = node["attrs"]
            if node["tag"] not in {"div", "img", "span"} or (node["text"].strip() and not allow_text):
                raise ValueError("unexpected text or element in probe")
            if "id" in attrs:
                self.ids[attrs["id"]] = i
            self.children[node["parent"]].append(i)
            keys = {"." + c for c in attrs.get("class", "").split()}
            keys.add("#" + attrs.get("id", ""))
            computed = {}
            for selector, values in rules:
                if selector in keys:
                    computed.update(values)
            computed.update(declarations(attrs.get("style", "")))
            self.styles.append(computed)
        if len(self.ids) != sum("id" in n["attrs"] for n in self.nodes):
            raise ValueError("duplicate probe ID")

    def handle_starttag(self, tag, attrs):
        keys = set(dict(attrs))
        if tag == "link" and dict(attrs) == {"rel": "stylesheet", "href": "/fonts/ahem.css"}:
            self.ahem = True
        allowed = {
            "div": {"class", "id", "style"}, "span": {"class", "id", "style"},
            "img": {"class", "id", "src"}, "html": set(), "body": {"onload"},
            "style": set(), "script": {"src"},
        }
        if (len(attrs) != len(keys) or keys - allowed.get(tag, keys) or
                any(k.startswith("on") for k in keys if tag != "body") or
                (tag == "link" and dict(attrs).get("rel") == "stylesheet" and
                 dict(attrs).get("href") != "/fonts/ahem.css")):
            raise ValueError("unsupported probe attributes or stylesheet")
        if tag == "script" and "src" in keys and dict(attrs)["src"] not in {
                "/resources/testharness.js", "/resources/testharnessreport.js"}:
            raise ValueError("unsupported external dependency")
        super().handle_starttag(tag, attrs)

    def handle_data(self, data):
        if self.special == "script":
            self.programs.append((self.getpos()[0], data))
        super().handle_data(data)

    def style(self, i, fields):
        values = self.styles[i]
        if values.keys() - set(fields):
            raise ValueError(f"unsupported probe properties: {values.keys() - set(fields)}")
        return values
