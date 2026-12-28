"""First formatted lines across Grid boundaries, including non-collapsing p margins.

These diagrams have no caption: the paragraph itself is the assertion. Preserve
its mixed text and explicit emphasis on both sides of the match relation.
"""
import re

from .fixtures import Fixture
from .harness_sources import declarations
from .parsing_cases import case
from .reference import SPACE

PATH = re.compile(r"grid-model/grid-(?:inline-)?(?:first-(?:letter|line)-00[123]|margins-no-collapse-001)\.html")
_RULE = re.compile(r"(\.[A-Za-z][\w-]*|body|div|p|strong|span)(?:::first-(line|letter))?\s*\{([^{}]*)}")
_INK = {"black": (0, 0, 0), "red": (255, 0, 0), "green": (0, 128, 0), "blue": (0, 0, 255)}


class Paragraph(Fixture):
    tags = {"div", "p", "strong", "span"}

    def handle_starttag(self, tag, attrs):
        allowed = {"class"} if tag in self.tags else set()
        data = dict(attrs)
        if (len(attrs) != len(data) or tag not in {"meta", "link"} and data.keys() - allowed
                or tag == "link" and data.get("rel") not in ("help", "match", "author")
                or tag in {"script", "img"} or "http-equiv" in data):
            raise ValueError("unsupported paragraph document")
        super().handle_starttag(tag, attrs)

    def handle_data(self, data):
        if not self.special and not self.stack and data.strip(SPACE):
            raise ValueError("loose paragraph text")
        super().handle_data(data)


def _rules(css):
    text = re.sub(r"/\*.*?\*/", " ", "\n".join(css), flags=re.S)
    if not text.isascii() or _RULE.sub("", text).strip(SPACE):
        raise ValueError("unsupported paragraph stylesheet")
    rules = []
    for selector, pseudo, body in _RULE.findall(text):
        style = declarations(body)
        if (pseudo and style.keys() != {"color"} or style.get("color", "black") not in _INK
                or style.get("display", "grid") not in ("grid", "inline-grid")
                or style.get("float", "left") != "left"
                or style.keys() - {"color", "display", "float"}):
            raise ValueError("unsupported paragraph declarations")
        rules.append((selector, {pseudo: style["color"]} if pseudo else style))
    return sorted(rules, key=lambda rule: rule[0].startswith("."))


def _style(node, rules):
    names = {"." + c for c in node["attrs"].get("class", "").split()}
    style = {}
    for selector, values in rules:
        if selector == node["tag"] or selector in names:
            style.update(values)
    return style


def _ink(prefix, color):
    return {prefix + channel: value for channel, value in zip("rgb", _INK[color], strict=True)}


def _fragments(p, children, rules):
    # Offsets refer to the concatenation of the paragraph's own text
    # nodes; a child can start or end in the middle of a word.
    start = 0
    for end, node in zip(p.get("offsets", []), children, strict=True):
        if node["tag"] not in ("strong", "span") or "offsets" in node:
            raise ValueError("unexpected paragraph inline")
        style = _style(node, rules)
        if style.keys() - {"color"}:
            raise ValueError("unsupported inline style")
        yield p["text"][start:end], False, None
        yield node["text"], node["tag"] == "strong", style.get("color")
        start = end
    yield p["text"][start:], False, None


def _runs(fragments):
    runs = []
    space = None
    for text, bold, color in fragments:
        if not re.fullmatch(r"[A-Za-z., \r\n\t\f]*", text):
            raise ValueError("unsupported paragraph characters")
        for token in re.findall(r"\s+|\S+", text):
            if token.isspace():
                if runs and space is None:
                    space = bold
                continue
            if not runs and not token[0].isalpha():
                raise ValueError("unsupported first-letter range")
            # Split the leading ASCII letter on both sides, independently
            # of the presence of a pseudo rule or explicit inline wrapper.
            for s in ([token] if runs else [token[:1], token[1:]]):
                if not s:
                    continue
                if len(s) > 48 or len(runs) >= 128:
                    raise ValueError("oversized paragraph")
                part = dict(paint_label=True, text_em=16, bold=bold, space=space is not None,
                            space_bold=bool(space))
                if color:
                    part.update(_ink("inline_", color))
                part.update({f"text_char_{i}": ord(c) for i, c in enumerate(s)})
                runs.append(part)
                space = None
    if not runs:
        raise ValueError("empty paragraph")
    return runs


def request(path, grid, *, floating):
    fixture = Paragraph(path, grid)
    if fixture.stack or fixture.executable or fixture.special or fixture.loose_text:
        raise ValueError("scripted or incomplete paragraph")
    rules = _rules(fixture.css)
    nodes = fixture.nodes
    (index,) = [i for i, node in enumerate(nodes) if node["tag"] == "p"]
    if (index > 2 or any(node["tag"] != "div" or node["text"].strip(SPACE) for node in nodes[:index])
            or any(n["parent"] != min(i-1, index) for i, n in enumerate(nodes))):
        raise ValueError("unexpected paragraph ancestors or siblings")
    body = dict(tag="body", attrs={})
    styles = [_style(n, rules) for n in [body, *nodes[:index+1]]]
    ctx = dict(margin_top=16, margin_bottom=16)
    if floating:
        if index or styles[0] or styles[-1].pop("float", None) != "left":
            raise ValueError("expected one left-floating paragraph")
        css, scopes = "", ["body", "paragraph"]
    else:
        display = styles[1 if index else 0].pop("display", None)
        if not display:
            raise ValueError("expected a grid container")
        css = "display:" + display
        ctx.update(body_grid=not index, nested=index == 2)
        scopes = ["body", *["grid", "item"][:index], "paragraph"]
    color = "black"
    for scope, style in zip(scopes, styles, strict=True):
        if style.keys() - {"line", "letter", "color"}:
            raise ValueError("unexpected paragraph formatting context")
        color = style.get("color", color)
        for pseudo in ("line", "letter"):
            if pseudo in style:
                ctx.update(_ink(f"{scope}_{pseudo}_", style[pseudo]))
    ctx.update(_ink("ink_", color))
    runs = _runs(_fragments(nodes[index], nodes[index+1:], rules))
    if (any("inline_r" in r for r in runs) and any(s.keys() & {"line", "letter"} for s in styles)):
        raise ValueError("competing inline and pseudo colors")
    return case(nodes[index]["line"], "reftest", css, "first-text-float" if floating else "first-text-grid",
                context=ctx, children=runs)


def pair(grid, name, ref):
    actual = request(grid / name, grid, floating=False)
    target = request(grid / ref, grid, floating=True)
    return actual | dict(reference=ref, reference_case=target)
