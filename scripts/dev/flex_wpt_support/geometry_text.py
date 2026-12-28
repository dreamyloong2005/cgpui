"""Text-only leaves: fixed Ahem advances or native glyph measurement."""
import re


def _font_px(raw):
    if not re.fullmatch(r"\d+(?:\.\d+)?px", raw):
        raise ValueError("requires pixel font size")
    return float(raw[:-2])


def _characters(prefix, text):
    limit = (128 if " " in text else 1024) if prefix == "text_char_" else 64
    if not 0 < len(text) <= limit or not all(32 <= ord(c) <= 126 for c in text):
        raise ValueError("unsupported native text or font family")
    return {prefix + str(i): ord(c) for i, c in enumerate(text)}


def text_fields(node, style):
    if "atom_fields" in node or "atom_lines" in node:
        mode = style.get("writing-mode", "horizontal-tb")
        fields = node.get("atom_fields") or dict(inline_atom_em=_font_px(style.get("font-size", "16px")),
                                                 atom_lines=node["atom_lines"])
        return dict(fields, vertical=mode != "horizontal-tb", vertical_rl=mode == "vertical-rl")
    text = node["text"]
    if node.get("anonymous_run") and text == " ":
        out = _characters("text_family_", node["default_family"])
        return dict(out, text_em=_font_px(style.get("font-size", "16px")), text_char_0=32, text_nbsp=True)
    if not text.strip(" \t\r\n\f"):
        return {}
    if "image" in node or style.get("display") in ("flex", "inline-flex"):
        raise ValueError("anonymous or image fallback text")
    if node.get("offsets") and not node.get("hard_lines"):
        raise ValueError("mixed inline content")
    if style.get("letter-spacing") or style.get("font-style", "normal") not in ("normal", "italic"):
        raise ValueError("unsupported text spacing or font style")
    if style.get("font-weight", "400") not in ("400", "700"):
        raise ValueError("unsupported text weight")
    lines = [" ".join(s.split()) for s in text.split("\0")]
    if not all(lines) or not text.replace("\0", "").isascii():
        raise ValueError("empty line or unsupported text encoding")
    family = style.get("font-family", node.get("default_family", "")).split(",")[0].strip(' "')
    em = _font_px(style.get("font-size", "16px"))
    out = {}
    mode = style.get("writing-mode", "horizontal-tb")
    if mode != "horizontal-tb":
        out.update(vertical=True, vertical_rl=mode.endswith("-rl"), sideways=mode.startswith("sideways-"))
    if "line-height" in style:
        out["line_height"] = _font_px(style["line-height"])
    if family.lower() == "ahem":
        if any(style.get(prop) for prop in ("font-style", "font-weight")):
            raise ValueError("styled Ahem")
        out.setdefault("line_height", em)
        words = [word for n, line in enumerate(lines)
                 for word in ([None] if n else []) + line.split()]
        widths = [-2 if word is None else len(word) * em for word in words]
        out.update(space_width=em, min_content=max(widths), max_content=em * max(map(len, lines)))
        out.update({f"word_{i}": width for i, width in enumerate(widths)})
    else:
        out.update(_characters("text_char_", " ".join(lines)))
        out["text_em"] = em
        if family in ("monospace", "sans-serif", "Courier New"):
            out[{"Courier New": "courier", "sans-serif": "sans_serif"}.get(family, family)] = True
        else:
            out.update(_characters("text_family_", family))
        if "font-style" in style:
            out["italic"] = style["font-style"] == "italic"
        if "font-weight" in style:
            out["label_bold"] = style["font-weight"] == "700"
        count = 0
        for line in lines[:-1]:
            count += len(line.split())
            out[f"text_break_{count}"] = True
    if len(out) > 1152:
        raise ValueError("too many text fields")
    return out


def hard_breaks(nodes, styles):
    """Fold bare br children into their text leaf, keeping CSSOM selection."""
    parents = {node["parent"] for node in nodes if node["tag"] == "br" and node["parent"] >= 0}
    parents -= {node["parent"] for node in nodes if node["tag"] != "br"}
    if not parents:
        return nodes, styles
    result, css, remap = [], [], {-1: -1}
    for i, (node, style) in enumerate(zip(nodes, styles, strict=True)):
        parent = node["parent"]
        if parent in parents:
            if node["attrs"] or style.get("selected") or style.get("display") != "inline":
                raise ValueError("styled or measured hard break")
            continue
        remap[i] = len(result)
        result.append(dict(node, parent=remap[parent], hard_lines=i in parents))
        css.append(style)
    return result, css
