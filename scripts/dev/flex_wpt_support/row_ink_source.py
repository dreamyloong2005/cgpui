"""Authored row colors and isolated word probes, independent of reference placement."""
from .panel_colors import color
from .position_style import edges


def describe(host, intrinsic=False):
    s = host["style"]
    rtl = s.get("direction", "ltr") == "rtl"
    if (rtl and not intrinsic) or s.get("border") not in (None, "1px solid black"):
        return None
    items = []
    for child in host["children"]:
        t = child["style"]
        if t.keys() & {"color", "font-family", "place-items", "border"}:
            return None
        if "text-align" in t and not (intrinsic and t["text-align"] == "right"):
            return None
        padding = edges(t, "padding")
        if padding["padding_top"] or padding["padding_bottom"]:
            return None
        info = dict(text=child["text"], fill=color(t.get("background")), left=padding["padding_left"])
        if rtl or t.get("text-align") == "right":
            info["right"] = padding["padding_right"]
        items.append(info)
    return dict(fill=color(s.get("background")), border="border" in s, items=items)


def requests(case, request):
    paintings, words = [], []
    panels = case["surface"]["labels"]
    if panels[0].get("formatted"):
        from . import row_formats
        return row_formats.requests(case, request)
    measures = case["boxes"][len(panels):]
    if any(not b.get("measure_text") for b in measures):
        raise ValueError("non-text sizing probe")
    for box, panel in zip(case["boxes"][:len(panels)], panels, strict=True):
        fields = [panel["fill"], 0 if panel["border"] else -1]
        for child, item in zip(box["children"], panel["items"], strict=True):
            fields.extend([item["fill"], -1, -1])
            probe = {k: v for k, v in child.items() if k == "text_em" or
                     k.startswith(("text_char_", "text_family_"))}
            if not probe.get("text_em"):
                raise ValueError("missing word font")
            line = request(dict(probe, measure_text=True)).removeprefix("layout -1 -1 ")
            words.append("panel glyph " + line + (" atlas" if measures else ""))
        tree = request(box).removeprefix("layout ")
        paintings.append("panel labels " + tree + " " + " ".join(map(str, fields)))
    return paintings + list(map(request, measures)) + words
