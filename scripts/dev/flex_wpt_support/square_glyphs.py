"""Bounded Ahem runs: real text inheritance or native break-all glyph paint."""
from copy import deepcopy
import re

from .geometry_boxes import available, native_box, pixels
from .geometry_offsets import body_margins
from .geometry_text import text_fields


def add_class(script, nodes):
    m = re.fullmatch(r"""(\w+)\.offset(?:Left|Top|Width|Height);\s*\1\.classList\.add\((['"])([\w-]+)\2\);?""",
                     script)
    if not m:
        raise ValueError("expected a flush followed by one class addition")
    after = deepcopy(nodes)
    target, = [n for n in after if n["attrs"].get("id") == m[1]]
    old = target["attrs"].get("class", "").split()
    if m[3] in old:
        raise ValueError("unchanged class")
    target["attrs"]["class"] = " ".join([*old, m[3]])
    return [nodes, after]


def run(nodes, styles, first, color):
    if not first < len(nodes) <= first + 2:
        return
    root, *children = nodes[first:]
    host, *items = styles[first:]
    css = items[0] if items else host
    if (host.get("display") != "flex" or len(items) > 1 or root["parent"] != -1 or
            any(n["tag"] != "div" for n in nodes[first:]) or css.get("font-family") != "Ahem" or
            css.get("color") == css.get("background-color") or css.get("line-height") != css.get("font-size")):
        return
    text = nodes[-1]["text"]
    if not re.fullmatch("X{1,64}", text) or children and (root["text"].strip() or children[0]["parent"] != first):
        return
    if "font-size" not in css:
        raise ValueError("missing glyph size")
    em = pixels(css["font-size"])
    rgb = color(css.get("color", "rgb(0, 0, 0)"))
    if rgb is None or not 0 < em <= 256 or any("writing-mode" in s or "direction" in s or
            any(k.startswith(("margin-", "border-")) and not k.endswith("-color") for k in s)
            for s in styles[first:]):
        raise ValueError("unsupported Ahem style")
    box_style = dict(host)
    center = box_style.pop("text-align", None) == "center"
    if "text-align" in host and not center:
        raise ValueError("unsupported text alignment")
    if box_style.get("word-break") == "break-all":
        del box_style["word-break"]
    box = native_box(dict(root, text=""), box_style, {}, True)
    available(box, host, {}, body_margins(styles))
    offset = box.get("relative_left", 0)
    if set(box) - {"style", "flex", "height", "width", "available_width", "relative_left"}:
        raise ValueError("unsupported run host")
    ink = [dict(fill=color(host.get("background-color")), edges={})]
    if children:
        style = dict(css)
        if style.pop("word-break", None) != "break-all" or center:
            raise ValueError("expected break-all")
        item = native_box(children[0], style, host, False)
        item.update(min_content=em, break_all=True, **{f"word_{i}": em for i in range(len(text))})
        fill = color(css.get("background-color"))
    elif center:
        if (host.get("flex-direction") != "column" or host.get("align-items") != "center"
                or len(text) != 1 or box.get("width", 0) < em):
            raise ValueError("centered run must shrink-wrap")
        item, fill = text_fields(dict(root, text=text), {"font-family": "Ahem", "font-size": css["font-size"]}), None
    else:
        if (len(text) != 1 or box["style"] != "display:flex" or offset or "width" in box or "height" in box):
            raise ValueError("expected an unconstrained anonymous glyph")
        box.update(run_ink=rgb, run_em=em)
        item = dict(text_anonymous=1, text_char_0=ord(text), text_em=em,
                    **{f"text_family_{i}": ord(ch) for i, ch in enumerate(css["font-family"])})
        fill = None
    if "run_ink" not in box:
        item.update(glyph_r=rgb >> 16, glyph_g=(rgb >> 8) & 255, glyph_b=rgb & 255)
    box["children"] = [item]
    ink.append(dict(fill=fill, edges={}, glyphs=[rgb]*len(text)))
    return [box], [dict(ink=ink, floating=False, absolute=False, offset=[offset, 0, 0, 0],
                        level=(0, bool(offset)), index=0)]
