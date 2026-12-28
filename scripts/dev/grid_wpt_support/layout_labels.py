"""Text-only Grid boxes for native checkLayout measurements."""
import re

from . import boxes


def anonymous(node, style, children, indices):
    # A contiguous in-flow text run creates one anonymous Grid item.
    # Keep its slot in depth-first native bounds without assigning any
    # of the parent's authored attributes or placement to that slot.
    text = node["text"].strip()
    if (children or node.get("has_comment") or not re.fullmatch(r"[a-zA-Z0-9]+", text) or
            not any(style.get(k) == "subgrid" for k in ("grid-template-columns", "grid-template-rows")) or
            style.keys() & {"word-break", "letter-spacing", "text-indent", "white-space"}):
        raise ValueError("anonymous text grid item")
    run = boxes.text_run(text, style)
    indices.append(None)
    return [run]


def leaf(node, style, parent, nested):
    text = node["text"]
    # Even an explicitly sized box can export a text baseline through
    # an ancestor grid. Only omit top-level labels on fixed tracks.
    if not nested and not style.get("native_strut") and boxes.fixed_item_label(text, style, parent):
        return {}
    if "font-family" in style:
        return boxes.text_run(text, style)
    label = text.strip()
    fixed_repeat = all(re.fullmatch(r"repeat\(auto-fill, [1-9]\d*px\)", parent.get(k, ""))
                       for k in ("grid-template-columns", "grid-template-rows"))
    if ((nested and not fixed_repeat) or node["tag"] != "div" or len(label) > 48 or
            style.keys() & {"white-space", "word-break", "text-indent", "letter-spacing",
                            "word-spacing", "font-weight", "font-style", "text-orientation"}):
        raise ValueError("unsupported default-font label")
    if style.get("writing-mode") in ("vertical-lr", "vertical-rl"):
        # Vertical Latin text rotates as a run. Each unbreakable hard
        # line uses its native measured advance and a central baseline.
        if not re.fullmatch(r"[a-zA-Z0-9]+(?:\0[a-zA-Z0-9]+)+", label) or "line-height" not in style:
            raise ValueError("expected hard vertical text lines")
        box = dict(vertical=True, vertical_rl=style["writing-mode"] == "vertical-rl",
                   line_height=boxes.px(style["line-height"]))
    else:
        repeated = any(re.fullmatch(r"repeat\(auto-fill, \d+%\)", parent.get(k, ""))
                       for k in ("grid-template-columns", "grid-template-rows"))
        locked = ("grid-row-start" in style and
                  re.fullmatch(r"\d+px(?: \d+px)*", parent.get("grid-template-columns", "")))
        if ("line-height" in style or not re.fullmatch(r"[a-zA-Z0-9]+(?: [a-zA-Z0-9]+)*", label) or
                not (style.get("native_strut") or repeated or locked or fixed_repeat)):
            raise ValueError("unsupported default-font label")
        box = {}
    box["text_em"] = boxes.px(style.get("font-size", "16px"))
    box.update({f"text_char_{i}": ord(c) for i, c in enumerate(label)})
    return box
