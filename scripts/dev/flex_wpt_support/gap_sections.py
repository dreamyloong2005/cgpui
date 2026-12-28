"""Inert section/div pairs: authored gap inputs and independent margin controls."""
import re

from .geometry_text import text_fields
from .position_source import declarations
from .position_style import PALETTE, px
from .reference_labels import defaults
from .reference_source import Diagram


class Section(Diagram):
    def handle_starttag(self, tag, attrs):
        if tag == "section":
            if attrs or self.stack:
                raise ValueError("unexpected gap section")
            return super().handle_starttag("div", [])
        if tag == "div" and (len(self.stack) != 1 or dict(attrs).keys() - {"id"}):
            raise ValueError("expected direct section items")
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag in ("section", "div") and len(self.stack) != (1 if tag == "section" else 2):
            raise ValueError("mismatched section tags")
        super().handle_endtag("div" if tag == "section" else tag)

    def handle_data(self, data):
        if len(self.stack) != 2:
            return super().handle_data(data)
        if "text" in self.stack[-1] or not re.fullmatch(r"[A-Za-z]+(?: [A-Za-z]+)*", data):
            raise ValueError("unexpected gap label")
        self.stack[-1]["text"] = data


def _matches(selector, item, index, count):
    if selector.startswith("#"):
        return selector[1:] == item["attrs"].get("id")
    if selector == "section > div":
        return True
    if selector == "section > div:not(:first-child)":
        return index > 1
    if selector == "section > div:not(:last-of-type)":
        return index < count
    if m := re.fullmatch(r"section > div:nth-child\((\d+)\)", selector):
        return index == int(m[1])
    raise ValueError("unexpected section selector: " + selector)


def _styles(doc):
    host, = doc.roots
    children = host["children"]
    if not children:
        raise ValueError("missing gap items")
    inherited, style, rules = {}, {}, []
    css = re.sub(r"/\*.*?\*/", " ", "\n".join(doc.styles), flags=re.S).strip()
    while css:
        rule = re.match(r"([^{}]+)\{([^{}]*)\}\s*", css)
        if not rule:
            raise ValueError("invalid section rule")
        props = dict(declarations(rule[2]))
        css = css[rule.end():]
        for name in rule[1].split(","):
            selector = name.strip()
            if selector == "body":
                inherited.update(props)
            elif selector == "section":
                style.update(props)
            else:
                rules.append((selector, props))
    if (inherited.keys() - {"writing-mode", "direction"} or
            inherited.get("writing-mode") not in (None, "vertical-lr", "vertical-rl") or
            inherited.get("direction") not in (None, "rtl")):
        raise ValueError("unexpected body cascade")
    if (style.keys() - {"display", "background-color", "block-size", "inline-size", "flex-direction",
                        "flex-wrap", "line-height", "gap"} or style.get("display") not in ("inline-flex", "flex")
            or style.get("flex-direction", "row") not in ("row", "column")
            or style.get("flex-wrap", "nowrap") not in ("nowrap", "wrap")):
        raise ValueError("unexpected section declaration")
    host["style"] = inherited | style
    for n, child in enumerate(children, 1):
        item = child["style"] = {}
        for selector, props in sorted(rules, key=lambda r: (r[0].startswith("#"), ":" in r[0])):
            if _matches(selector, child, n, len(children)):
                item.update(props)
        if item.keys() - {"background-color", "color", "inline-size", "block-size", "width", "flex",
                          "margin-inline-start", "margin-inline-end", "margin-block",
                          "margin-block-start", "margin-block-end"}:
            raise ValueError("unexpected section item declaration")
    return host


def length(value, basis, em):
    if value is None:
        return None
    if m := re.fullmatch(r"calc\((\d+)% - ([.\d]+(?:px|rem))(?: / ([1-9]\d*))?\)", value):
        return basis * int(m[1]) / 100 - length(m[2], None, em) / int(m[3] or 1)
    if value.endswith("rem"):
        return float(value[:-3]) * em
    return px(value)


def _css(style, *keys):
    return " ".join(f"{k}: {v};" for k, v in style.items() if k in keys)


def _visual(host):
    s = host["style"]
    labels = [[n.get("text"), PALETTE[n["style"].get("color", "black")],
               PALETTE[n["style"]["background-color"]]] for n in host["children"]]
    return [s.get("direction"), s.get("writing-mode"), s.get("line-height"),
            s["display"], PALETTE[s["background-color"]], labels]


def pair(test, target, browser):
    root, control = _styles(test), _styles(target)
    s = root["style"]
    if _visual(root) != _visual(control) or "gap" not in s or "gap" in control["style"]:
        raise ValueError("expected identical paints, labels and a gap-free control")
    needs_font = any("text" in node for node in root["children"]) or "rem" in s["gap"]
    family, em = defaults(browser) if needs_font else (None, None)
    vertical = "writing-mode" in s
    inline, block = ("height", "width") if vertical else ("width", "height")
    body = 584 if vertical else 784  # 800x600 WPT viewport, UA body margins.
    box = {"available_" + inline: body, "children": [],
           "style": _css(s, "display", "gap", "flex-direction", "flex-wrap", "writing-mode", "direction")}
    for dim, key in ((inline, "inline-size"), (block, "block-size")):
        if key in s:
            box[dim] = px(s[key])
    labels = []
    for node in root["children"]:
        t = node["style"]
        if any(k.startswith("margin") for k in t):
            raise ValueError("unexpected margin on subject")
        child = dict(style=_css(s | t, "flex", "writing-mode", "direction"))
        for dim, key in ((inline, "inline-size"), (block, "block-size"), ("width", "width")):
            if key in t:
                if dim in child:
                    raise ValueError("conflicting physical and logical dimensions")
                basis = box.get(dim, body if dim == inline and s["display"] == "flex" else None)
                child[dim] = length(t[key], basis, em)
        if "text" in node:
            font = {k: s[k] for k in ("line-height", "writing-mode") if k in s}
            fields = text_fields(dict(text=node["text"], default_family=family),
                                 {"font-size": f"{em}px", **font})
            child.update(fields)
            # Plain text, no Flex layout or dimensions from either document.
            labels.append(dict(measure_text=True, **fields))
        box["children"].append(child)
    return dict(boxes=[box, *labels], comparison="margin-control-border-boxes", surface=dict(gap=True),
                identities=_visual(root), expected=dict(control=control, body=body, em=em))
