"""Fixed text rows with per-item color, centered grid labels or square Ahem words."""
import re

from .panel_colors import color
from .position_style import edges
from . import row_ink_source


def panels(test, target, fixed, em):
    source = [row_ink_source.describe(host, not fixed) for host in test.roots]
    controls = [row_ink_source.describe(host, not fixed) for host in target.roots]
    if fixed and not (all(source) and all(controls)):
        source = [describe(host, em) for host in test.roots]
        controls = [describe(host, em) for host in target.roots]
    return source, controls


def describe(host, em):
    s = host["style"]
    if s.get("border") not in (None, "1px solid black"):
        raise ValueError("unsupported row decoration")
    rtl = s.get("direction") == "rtl"
    items = []
    for node in host["children"]:
        t = node["style"]
        text = node["text"]
        if any(edges(t, "padding").values()) or "border" in t:
            raise ValueError("unsupported formatted word edge")
        align = t.get("text-align", "right" if rtl else "left")
        if t.get("place-items") == "center" and t.get("display") == "inline-grid":
            align = "center"
        elif "place-items" in t or align not in ("right", "left"):
            raise ValueError("unsupported formatted word alignment")
        info = dict(text=text, fill=color(t.get("background")), align=align, ink=color(t.get("color", "black")))
        if "font-family" in t:
            if t["font-family"] != "ahem" or not re.fullmatch("a+", text) or align != "left":
                raise ValueError("unsupported Ahem word")
            info["ahem"] = em
        items.append(info)
    return dict(formatted=True, fill=color(s.get("background")), border="border" in s, items=items)


def requests(case, request):
    panels, probes = [], []
    for box, info in zip(case["boxes"], case["surface"]["labels"], strict=True):
        fields = [info["fill"], 0 if info["border"] else -1]
        for child, word in zip(box["children"], info["items"], strict=True):
            fields.extend([word["fill"], -1, word["ink"], int(word["align"] == "center")])
            if "ahem" in word:
                if child["word_0"] != word["ahem"] * len(word["text"]):
                    raise ValueError("Ahem advance differs from its em size")
                continue
            probe = {k: v for k, v in child.items() if k.startswith(("text_family_", "text_char_")) or k == "text_em"}
            line = request(dict(probe, measure_text=True)).removeprefix("layout -1 -1 ")
            probes.append("panel glyph " + line + " metrics")
        tree = request(box).removeprefix("layout ")
        panels.append("panel formatted " + tree + " " + " ".join(map(str, fields)))
    return panels + probes
