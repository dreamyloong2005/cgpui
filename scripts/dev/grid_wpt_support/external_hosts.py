"""Clipped blocks in Quirks Mode and normal-flow forced-line references."""
import re

from . import boxes, diagram, glyph_paint, reference
from .parsing_cases import case
from .reftest_header import DiagramFixture

BREAK = "../css-flexbox/anonymous-flex-item-split-ref.html"
QUIRKS = "../../quirks/reference/green-100px-square-no-red.html"


class _Lines(DiagramFixture):
    def handle_data(self, data):
        if not self.stack and not self.special and data.strip(reference.SPACE):
            i = len(self.nodes)
            if i not in (1, 2) or not re.fullmatch(r"[a-zA-Z]+", data.strip(reference.SPACE)):
                raise ValueError("unexpected loose reference text")
            node = self.nodes[i-1]
            if "following_word" in node:
                raise ValueError("discontinuous reference line")
            node["following_word"] = data.strip(reference.SPACE)
            return
        super().handle_data(data)


def source(path, grid):
    lines = _Lines(path, grid)
    if (lines.stack or lines.special or lines.loose_text or lines.css or lines.executable or
            lines.document_attrs or [n["tag"] for n in lines.nodes] != ["p", "br"] or
            any(n["parent"] != -1 or n["attrs"] or "following_word" not in n for n in lines.nodes)):
        raise ValueError("expected two unstyled lines and a caption")
    return dict(selector="*", nodes=lines.nodes, css="", images=[], check_wrapper=True)


def split(test, styles, i, ref, ref_styles, j, name, flush):
    root = test[i]
    if (len(test) != i+2 or root["tag"] != "div" or root.get("has_comment") or
            len(root.get("offsets", [])) != 1 or test[-1]["tag"] != "span" or
            test[-1]["parent"] != i or test[-1]["text"] or
            styles[i] != {"selected": True, "display": "grid"} or
            styles[-1] != {"selected": True, "position": "absolute"} or
            j != 1 or len(ref) != 2 or ref[j]["tag"] != "br" or
            ref_styles[j] != {"display": "inline", "selected": True} or
            any("following_word" not in n for n in ref)):
        raise ValueError("unsupported split anonymous Grid runs")
    anchor, = root["offsets"]
    parts = [root["text"][:anchor], root["text"][anchor:]]
    if any(not re.fullmatch(r"[a-zA-Z]+", part.strip(reference.SPACE)) for part in parts):
        raise ValueError("unsupported anonymous line text")
    # Keep the raw direct text for make_grid_items, separately from its
    # word-level glyph coverage checks. The separator stays in the tree.
    children = [dict(glyph_paint.label(text, {}), declarations=text) for text in parts]
    children.insert(1, dict(absolute=True, viewport_cb=True))
    context = dict(width=800 if flush else 784)
    target = case(ref[j]["line"], "reftest", property="external-break", context=context.copy(),
                  children=[glyph_paint.label(n["following_word"], {}) for n in ref])
    return case(root["line"], "reftest", boxes.template(styles[i]), "external-split", context=context,
                children=children, reference=name, reference_case=target)


def clip(nodes, styles, i):
    if (len(nodes) != i+3 or [n["parent"] for n in nodes[i:]] != [-1, i, i+1] or
            any(n["text"].strip(reference.SPACE) for n in nodes[i:]) or
            any(n["tag"] != "div" for n in nodes[i:-1]) or nodes[-1]["tag"] not in ("canvas", "div")):
        raise ValueError("expected a single clipped block and Grid item")
    frame, grid, item = styles[i:]
    if (frame.keys() != {"width", "height", "overflow-x", "overflow-y", "selected", "background-color"} or
            any(frame["overflow-"+k] != "hidden" for k in "xy") or
            min(boxes.px(frame["width"]), boxes.px(frame["height"])) <= 0 or
            grid.keys() - {"display", "position", "left", "top", "selected"} or
            grid.get("display") != "grid" or grid.get("position") != "relative" or
            item.keys() - {"selected", "width", "height", "aspect-ratio", "background-color",
                           "overflow-x", "overflow-y"} or
            not re.fullmatch(r"\d+(?:\.\d+)?%", item.get("height", ""))):
        raise ValueError("unsupported clipped Grid or overflow")
    if nodes[-1]["tag"] == "canvas":
        if not nodes[-1].get("image", {}).get("image_canvas"):
            raise ValueError("missing canvas dimensions")
    elif item.keys() & {"overflow-x", "overflow-y", "aspect-ratio"}:
        raise ValueError("unsupported clipped block child")
    content = diagram.request(nodes, styles, i+1, parent=frame)
    child = dict(boxes.dimensions(grid), template=content["declarations"], stack_level_zero=True,
                 children=content["children"])
    outer = boxes.dimensions(frame, root=True)
    diagram.put_color(outer, "fill", reference.color(frame["background-color"]))
    return case(nodes[i]["line"], "reftest", property="external-clip", context=outer, children=[child])
