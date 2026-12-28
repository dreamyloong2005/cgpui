"""Project one authored panel; send only source styles, phases and isolated text."""
import re
from .panel_colors import color
from .position_style import edges, px


def _fill(css):
    v = css.get("background", css.get("background-color"))
    if v and re.fullmatch(r"#[0-9a-f]{3}", v):
        return int("".join(c*2 for c in v[1:]), 16)
    return color(v)


def _item(node):
    s, text = node["style"], node.get("text", "")
    align = s.get("text-align", "left")
    if (any(edges(s, "padding").values()) or s.get("direction", "ltr") != "ltr" or
            align not in ("left", "center") or s.get("writing-mode") not in (None, "vertical-lr")):
        raise ValueError("invalid label alignment")
    item = dict(text=text, fill=_fill(s), ink=color(s.get("color", "black")) if text else -1,
                center=align == "center", z=int(s.get("z-index", 0)), vertical="writing-mode" in s)
    if text and "line-height" in s:
        item["line"] = px(s["line-height"])
        if item["line"] <= 0:
            raise ValueError("invalid label line height")
    if s.get("font-family") == "Ahem":
        em = px(s["font-size"])
        # The pinned Ahem digits and hyphen-minus have full-em ink.
        if not re.fullmatch(r"[1-3]-[1-3]", text) or item.get("line") != em:
            raise ValueError("unsupported labelled Ahem word")
        item["ahem"] = em
    return item


def describe(host):
    css = host["style"]
    if css.get("border") not in (None, "1px solid black"):
        raise ValueError("unknown label border")
    return dict(fill=_fill(css), border="border" in css, items=list(map(_item, host["children"])))


def _words(box, item, request):
    if "ahem" in item:
        if box["word_0"] != item["ahem"] * len(item["text"]):
            raise ValueError("inconsistent Ahem word")
        return
    fields = {k: v for k, v in box.items() if k == "text_em" or k.startswith("text_family_")}
    if any(box[f"text_char_{i}"] != ord(c) for i, c in enumerate(item["text"])):
        raise ValueError("label text and tree differ")
    for word in item["text"].split():
        chars = {f"text_char_{i}": ord(c) for i, c in enumerate(word)}
        tree = request(dict(fields, **chars, measure_text=True)).removeprefix("layout -1 -1 ")
        yield "panel glyph " + tree + " spacing"


def requests(case, request):
    panels = case["surface"]["label_flow"]
    n = len(panels)
    phases = [case["before"], *case["during"]] if "before" in case else []
    if any(len(state) != n for state in phases) or any(not b.get("measure_text") for b in case["boxes"][n:]):
        raise ValueError("invalid label snapshots or intrinsic probes")
    lines, words = [], []
    for i, panel in enumerate(panels):
        box = case["boxes"][i]
        fields = [panel["fill"], 0 if panel["border"] else -1]
        for child, item in zip(box["children"], panel["items"], strict=True):
            fields.extend((item["fill"], item["ink"], int(item["center"]), item["z"]))
            words.extend(_words(child, item, request))
        tree = " ".join(request(state[i]).removeprefix("layout ") for state in [*phases, case["boxes"]])
        lines.append(f"panel label_flow {len(phases)} {tree} " + " ".join(map(str, fields)))
    return lines + list(map(request, case["boxes"][n:])) + words
