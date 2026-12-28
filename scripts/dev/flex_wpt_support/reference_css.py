"""Small static cascade for empty divs with solid backgrounds and pixel sizes."""
import re

COLORS = {"transparent": None, "white": 0xffffff, "red": 0xff0000, "green": 0x008000,
          "blue": 0x0000ff, "black": 0x000000, "yellow": 0xffff00, "lime": 0x00ff00,
          "orange": 0xffa500, "gray": 0x808080, "#000": 0x000000}
LENGTHS = {"width", "height", "max-width", "max-height", "min-width", "min-height",
           "margin-left", "margin-top", "top", "left"}
FLEX = {
    "flex-grow": r"-?(?:\d*\.)?\d+",
    "flex-shrink": r"-?(?:\d*\.)?\d+",
    "flex-basis": r"(?:auto|0|-?(?:\d*\.)?\d+(?:px|%))",
    "flex-direction": r"(?:column|row)(?:-reverse)?",
    "flex-wrap": r"wrap(?:-reverse)?|nowrap",
    "flex-flow": r"wrap|nowrap|wrap-reverse",
    "flex": r"none|\d+|(?:\d+|calc\(infinity\)) \d+ (?:auto|\d+px)",
    "order": r"-?\d+",
    "align-items": r"stretch|center|flex-start|flex-end",
    "align-self": r"auto|stretch|center|flex-start|flex-end",
    "align-content": r"stretch|center|flex-start|flex-end|space-(?:between|around|evenly)",
    "justify-content": r"stretch|center|flex-start|flex-end|space-(?:between|around|evenly)",
}


def _bands(value):
    """Accept only abrupt, abutting pairs of stops, never smooth interpolation."""
    match = re.fullmatch(r"(repeating-)?linear-gradient\(to (right|bottom),\s*(.+)\)", value, re.S)
    if not match:
        raise ValueError("unsupported gradient")
    stops = []
    for part in match[3].split(","):
        stop = re.fullmatch(r"(\w+)\s+(0|\d+px)", part.strip())
        if not stop or COLORS.get(stop[1]) is None:
            raise ValueError("unsupported gradient stop")
        stops.append((int(stop[2].removesuffix("px")), COLORS[stop[1]]))
    end, bands = 0, []
    for (start, first), (finish, last) in zip(stops[::2], stops[1::2], strict=True):
        if start != end or finish <= start or first != last:
            raise ValueError("gradient contains interpolation")
        bands.append([start, finish, first])
        end = finish
    return dict(axis=match[2], repeat=bool(match[1]), bands=bands)


def _declarations(css):
    for decl in css.split(";"):
        if not decl.strip():
            continue
        prop, value = (part.strip().lower() for part in decl.split(":", 1))
        if prop in ("background", "background-color") and value in COLORS:
            yield "fill", COLORS[value]
        elif prop == "background" and "gradient(" in value:
            yield "fill", _bands(value)
        elif prop in ("border", "border-right") and (side := re.fullmatch(r"(\d+)px solid (#?\w+)", value)):
            if COLORS.get(side[2]) is None:
                raise ValueError("unsupported border color")
            yield prop.replace("-", "_"), [int(side[1]), COLORS[side[2]]]
        elif prop == "height" and value == "100%":
            yield "height_percent", 100
        elif prop == "float" and value == "left":
            yield prop, value
        elif prop in LENGTHS and re.fullmatch(r"0|-?\d+px", value):
            number = int(value.removesuffix("px"))
            if number < 0 and prop not in ("margin-top", "top"):
                raise ValueError("unsupported negative dimension")
            yield prop.replace("-", "_"), number
        elif (prop, value) in (("display", "flex"), ("display", "inline-block"), ("position", "relative")):
            yield prop, value
        elif prop in FLEX and re.fullmatch(FLEX[prop], value):
            # In particular, negative grow/shrink/basis must reach the native
            # parser. The adapter does not replace invalid values with defaults.
            yield prop, value
        else:
            raise ValueError(f"unsupported declaration: {decl}")


def _rules(styles):
    css = re.sub(r"/\*.*?\*/", " ", "\n".join(styles), flags=re.S).strip()
    while css:
        rule = re.match(r"([^{}]+)\{([^{}]*)\}\s*", css)
        if not rule:
            raise ValueError("unsupported rule")
        declarations = list(_declarations(rule[2]))
        for selector in rule[1].split(","):
            match = re.fullmatch(r"(div|[.#][\w-]+)(?:(\s*>\s*|\s+)div)?", selector.strip())
            if not match:
                raise ValueError(f"unsupported selector: {selector}")
            base, relation = match.groups()
            rank = (base.startswith("#"), base.startswith("."), int(base == "div") + bool(relation))
            yield rank, base, relation, declarations
        css = css[rule.end():]


def _matches(node, base):
    attrs = node["attrs"]
    return (base == "div" or base == "#" + attrs.get("id", "") or
            (base.startswith(".") and base[1:] in attrs.get("class", "").split()))


def cascade(diagram):
    rules = sorted(_rules(diagram.styles), key=lambda row: row[0])

    def visit(node, ancestors):
        style = {}
        for _, base, relation, declarations in rules:
            targets = [node] if not relation else ancestors[-1:] if ">" in relation else ancestors
            if any(_matches(target, base) for target in targets):
                style.update(declarations)
        style.update(_declarations(node["attrs"].get("style", "")))
        if ({"border", "border_right"} <= style.keys() or {"height_percent", "height"} <= style.keys() or
                ("flex" in style and style.keys() & {"flex-grow", "flex-shrink", "flex-basis"}) or
                ("flex-flow" in style and style.keys() & {"flex-direction", "flex-wrap"})):
            raise ValueError("mixed shorthand or dimension units")
        node["style"] = style
        for child in node["children"]:
            visit(child, [*ancestors, node])

    for node in diagram.roots:
        visit(node, [])
