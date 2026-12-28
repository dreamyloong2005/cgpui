"""Compare the entire page when a match relation has different captions."""
from . import boxes, diagram, first_text, reference
from .parsing_cases import case
from .reftest_header import caption


_PARAGRAPH = {"selected": True, "margin-top": "16px", "margin-bottom": "16px"}


def matches(nodes, css, target, styles):
    # Paired, identical captions can use the normal diagram comparison.
    # Otherwise preserve both full pages, including all emphasis and ink.
    if nodes[0]["tag"] != "p" or target[0]["tag"] != "p" or css[0] != _PARAGRAPH or styles[0] != _PARAGRAPH:
        return False
    head, start = caption(nodes, css)
    other, index = caption(target, styles)
    return (head != other and nodes[start]["tag"] == "div" and css[start].get("display") == "grid" and
            not css[start].keys() & {"position", "float", "clear"} and
            index == len(target) - 1 and "display" not in styles[index])


def _page(nodes, styles):
    _, start = caption(nodes, styles)
    if (nodes[0]["tag"] != "p" or nodes[0]["parent"] != -1 or
            styles[0] != _PARAGRAPH or
            any(n["tag"] != "strong" or n["parent"] != 0 or
                s != {"selected": True, "display": "inline", "font-weight": "700"}
                for n, s in zip(nodes[1:start], styles[1:start], strict=True))):
        raise ValueError("unsupported paragraph before diagram")
    runs = first_text._runs(first_text._fragments(nodes[0], nodes[1:start], []))
    ctx = dict(margin_top=16, margin_bottom=16, caption_runs=len(runs))
    families = {n.get("default_family") for n in nodes[:start] if n["text"].strip(reference.SPACE)}
    if len(families) != 1 or not (family := families.pop()):
        raise ValueError("expected a single caption font family")
    ctx["default_family"] = family
    if styles[start].get("display") == "grid":
        row = diagram.request(nodes, styles, start)
        if row.get("property") or row.get("images") or row.get("backdrop"):
            raise ValueError("unsupported captioned Grid")
        root = row["context"].copy()
        ctx["em"] = root.pop("em", 16)
        runs.append(dict(root, template=row["declarations"], children=row["children"]))
    else:
        style = styles[start]
        if (start != len(nodes)-1 or nodes[start]["tag"] != "div" or nodes[start]["text"].strip() or
                set(style) != {"width", "height", "background-color", "selected"}):
            raise ValueError("expected a plain reference block after the caption")
        rect = boxes.dimensions(style, root=True)
        diagram.put_color(rect, "fill", reference.color(style["background-color"]))
        runs.append(rect)
    return case(nodes[0]["line"], "reftest", property="model-caption", context=ctx, children=runs)


def pair(nodes, css, target, styles, ref):
    return _page(nodes, css) | dict(reference_case=_page(target, styles), reference=ref)
