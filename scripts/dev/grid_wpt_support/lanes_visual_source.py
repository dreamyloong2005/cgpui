"""Authenticated intrinsic gallery stylesheet and authored ch multipliers."""
from hashlib import sha256
import re

from .reftest_header import DiagramFixture

PATH = re.compile(r"grid-lanes/intrinsic-sizing/grid-lanes-intrinsic-sizing-(?:rows|cols)-[a-z0-9-]+\.html")
SHEET = "support/grid-lanes-intrinsic-sizing-visual.css"
DIGEST = "63dfd9b1a3c227186df52ead922730b0aff7ada182ba4ec6eb8f28618b8b476e"
RULE = re.compile(r"\s*(grid|item|\.mix2? grid|\.hidden|grid > item:nth-child\([1-9]\d*\))\s*\{([^{}]*)\}")
FIELDS = {"display", "font-family", "font-size", "grid-template-columns", "grid-template-rows",
          "grid-auto-flow", "grid-auto-rows", "gap", "border", "padding", "vertical-align",
          "height", "width", "min-height", "min-width", "max-height", "max-width",
          "align-items", "align-self", "justify-self", "background-color", "fit-tolerance",
          "grid-row", "grid-column", "grid-area", "writing-mode", "text-orientation",
          "visibility", "opacity"}


class Panels(DiagramFixture):
    # Keep the intervening whitespace: different inline break opportunities
    # invalidate the proof that matching tile advances compose identically.
    def handle_starttag(self, tag, attrs):
        if tag in ("section", "grid", "item"):
            allowed = {"class", "style"} | ({"title"} if tag == "grid" else set())
            if len(dict(attrs)) != len(attrs) or any(k not in allowed for k, _ in attrs):
                raise ValueError("unexpected intrinsic panel attribute")
        super().handle_starttag(tag, attrs)
        if tag == "grid" and self.nodes[-1]["parent"] == -1:
            self.nodes[-1]["gap_before"] = self._top_space
            self._top_space = False


def _declarations(text):
    result = {}
    for declaration in text.split(";"):
        if not declaration.strip():
            continue
        key, sep, value = (s.strip() for s in declaration.partition(":"))
        if (not sep or key not in FIELDS or key in result and key not in ("grid-row", "grid-column") or
                not re.fullmatch(r"[-a-zA-Z0-9#.,+()/ \t\n]+", value) or "url(" in value or "var(" in value):
            raise ValueError("unsupported visual panel declaration")
        result[key] = value
    return result


def _rules(text):
    rules = {}
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    while text.strip():
        rule = RULE.match(text)
        if not rule or rule[1] in rules:
            raise ValueError("unsupported visual panel selector")
        props = _declarations(rule[2])
        if rule[1].startswith("grid >") and props.keys() != {"background-color"}:
            raise ValueError("unexpected structural panel rule")
        rules[rule[1]] = props
        text = text[rule.end():]
    return rules


def _multipliers(nodes, rules):
    # CSSOM would replace ch with browser-specific pixels. Preserve the
    # winning declaration for the supported selectors, including overrides.
    for i, n in enumerate(nodes):
        parent = n["parent"]
        tag, attrs = n["tag"], n["attrs"]
        if (tag not in ("section", "grid", "item") or attrs.keys() - {"style", "class"} or
                parent >= i or tag == "section" and (parent != -1 or "style" in attrs) or
                tag == "grid" and parent != -1 and nodes[parent]["tag"] != "section" or
                tag == "item" and (parent < 0 or nodes[parent]["tag"] != "grid")):
            raise ValueError("unexpected intrinsic panel tree")
        props = rules.get(tag, {})
        if tag == "grid" and parent >= 0:
            cls = nodes[parent]["attrs"].get("class", "")
            props = props | rules.get("."+cls+" grid", {})
        if tag == "item" and attrs.get("class") == "hidden":
            props = props | rules.get(".hidden", {})
        elif "class" in attrs and (tag != "section" or not re.fullmatch("[a-z0-9]+", attrs["class"])):
            raise ValueError("unsupported panel class")
        props = props | _declarations(attrs.get("style", ""))
        units = {k: v for k, v in props.items() if re.search(r"\dch\b", v, re.I)}
        if units.keys() - {"width", "height", "min-height", "grid-template-columns", "grid-template-rows"}:
            raise ValueError("unsupported panel ch unit")
        n["visual_units"] = units


def source(path, grid):
    fixture = Panels(path, grid)
    css = "\n".join(fixture.css)
    match = re.match(r'\s*@import\s+"' + re.escape(SHEET) + r'";', css)
    if (not match or fixture.stack or fixture.special or fixture.loose_text or fixture.executable or
            any(fixture.document_attrs.values()) or not 1 < len(fixture.nodes) <= 256):
        raise ValueError("expected a static intrinsic gallery")
    sheet = path.parent / SHEET
    if not sheet.is_file() or sha256(sheet.read_bytes()).hexdigest() != DIGEST:
        raise ValueError("unverified visual panel stylesheet")
    local = css[match.end():]
    _multipliers(fixture.nodes, _rules(local))
    return dict(selector="*", css=sheet.read_text(encoding="utf-8") + "\n" + local, nodes=fixture.nodes,
                images={}, check_wrapper=True, intrinsic_gallery=True)
