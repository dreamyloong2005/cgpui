"""Opaque panel brushes and Ahem letters; no control positions in requests."""
from .panel_colors import color
from .position_style import px


def _stroke(css):
    width, kind, shade = css["border"].split()
    if kind != "solid" or px(width) <= 0:
        raise ValueError("unsupported writing host border")
    return px(width), color(shade)


def _item(node):
    s = node["style"]
    size, face = s["font"].split()
    words = node["text"].split()
    if (face != "Ahem" or not words or any(len(w) != 1 or w not in "pbce" for w in words)
            or s["direction"] not in ("ltr", "rtl")):
        raise ValueError("unsupported Ahem glyph")
    return dict(fill=color(s["background"]), stroke=_stroke(s), letters="".join(words),
                em=px(size), mode=s["writing-mode"], rtl=s["direction"] == "rtl")


def describe(host, items):
    if "background" in host["style"]:
        raise ValueError("decorated writing panel")
    return dict(stroke=_stroke(host["style"]), items=list(map(_item, items)))


def requests(case, request):
    lines = []
    for box, panel in zip(case["boxes"], case["surface"]["writing"], strict=True):
        fields = [panel["stroke"][1]]
        for child, item in zip(box["children"], panel["items"], strict=True):
            if not child.get("word_0") or not item["letters"] or set(item["letters"])-set("pbce"):
                raise ValueError("invalid Ahem run")
            fields.extend([item["fill"], item["stroke"][1], item["letters"]])
        tree = request(box).removeprefix("layout ")
        lines.append("panel writing " + tree + " " + " ".join(map(str, fields)))
    return lines
