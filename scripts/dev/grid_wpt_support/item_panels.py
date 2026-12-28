"""Single Grid panels with replaced descendants, suppressed spans or clipped ink."""
import re

from . import ahem_reference, backdrop, boxes, diagram, reference, vector_images
from .parsing_cases import case
from .reftest_header import DiagramFixture, stylesheet

PATH = re.compile(r"grid-items/(?:grid-item-inline-contribution-00[1-5]|percentage-block-size-transfer-through-item-001"
                  r"|grid-(?:inline-)?items-003|replaced-element-(?:00[127]|010)|grid-items-contribution-negative-margins)\.html")
_FRAME = {"selected", "display", "grid-template-columns", "grid-template-rows", "background-color", "width", "height"}


class Panel(DiagramFixture):
    tags = DiagramFixture.tags | {"svg"}

    def handle_starttag(self, tag, attrs):
        super().handle_starttag(tag, attrs)
        if tag == "svg":
            data = dict(attrs)
            if (data.keys() != {"style", "viewbox"} or len(attrs) != 2 or
                    not re.fullmatch(r"0 0 [1-9]\d{0,2} [1-9]\d{0,2}", data["viewbox"] or "") or
                    not re.fullmatch(r"\s*background:\s*[a-z]+;\s*(?:height|width):\s*\d+px;\s*", data["style"] or "")):
                raise ValueError("expected an undecorated viewBox and CSS size")
            self.nodes[-1]["viewbox"] = data["viewbox"]

    def handle_endtag(self, tag):
        # In body, </div> pops through the in-scope div. Admit only an
        # empty HTML canvas immediately inside that div, not fallback DOM.
        if tag == "div" and len(self.stack) >= 2 and self.nodes[self.stack[-1]]["tag"] == "canvas":
            canvas = self.nodes[self.stack[-1]]
            if (self.nodes[self.stack[-2]]["tag"] != "div" or canvas.get("offsets") or
                    canvas["text"].strip(reference.SPACE)):
                raise ValueError("unsupported canvas fallback")
            super().handle_endtag("canvas")
        super().handle_endtag(tag)


def source(path, grid):
    doc = Panel(path, grid)
    if (doc.stack or doc.special or doc.loose_text or doc.document_attrs or doc.executable or not doc.nodes):
        raise ValueError("expected inert item diagram")
    css = stylesheet(doc.css)
    if any("viewbox" in n for n in doc.nodes):
        # No SVG-namespace dependent styling: only inline background and
        # one CSS length participate in the inert cascade.
        if not re.fullmatch(r"\s*#reference-overlapped-red\s*\{[\w\s:;.-]+\}\s*", css):
            raise ValueError("unexpected SVG styling")
    doc.nodes[0]["item_panel"] = True
    return dict(selector="*", nodes=doc.nodes, css=css, check_wrapper=True)


def _canvas(nodes, styles, i, context):
    n = len(nodes)-i
    if (n not in (3, 5) or [a["tag"] for a in nodes[i:]] != ["div", "div", "canvas", "div", "div"][:n] or
            [a["parent"] for a in nodes[i:]] != [-1, i, i+1, i, i+3][:n] or
            any(a["text"].strip(reference.SPACE) for a in nodes[i:])):
        raise ValueError("expected one canvas and an optional sibling block")
    children = []
    for j in range(i+1, len(nodes)):
        s, node = styles[j], nodes[j]
        box = boxes.dimensions(s)
        if j == i+2:
            fields = {"selected", "display", "height", "background-color", "aspect-ratio", "overflow-x", "overflow-y"}
            asset = node.get("image", {})
            if (s.keys() - fields or s.get("display", "block") not in ("inline", "block") or
                    not re.fullmatch(r"[1-9]\d*%", s.get("height", "")) or
                    not asset.get("image_canvas") or s.get("aspect-ratio") !=
                    f"auto {asset.get('image_width')} / {asset.get('image_height')}"):
                raise ValueError("unsupported percentage canvas")
            box.update(node["image"])
            children[0]["inline_canvas"] = s.get("display") == "inline"
        elif j == i+4:
            if s.keys() - {"selected", "width", "height"} or boxes.px(s.get("height", "")) <= 0:
                raise ValueError("unsupported sibling block size")
        elif s.keys() - {"selected", "grid-row-start", "grid-row-end", "background-color", "height"}:
            raise ValueError("unexpected canvas host")
        diagram.decorate(node, s, box, False)
        children.append(box)
    return case(nodes[i]["line"], "reftest", boxes.template(styles[i]), "canvas-item",
                context=context, children=children)


def request(nodes, styles, i, flush):
    nodes, styles, i, layers = backdrop.peel(nodes, styles, i, baseline_host=True)
    frame = styles[i]
    if (nodes[i]["parent"] != -1 or nodes[i]["tag"] != "div" or nodes[i]["text"].strip(reference.SPACE)
            or frame.get("display") not in ("grid", "inline-grid") or len(nodes) <= i+1):
        raise ValueError("unexpected item grid")
    context = boxes.root_box(frame, {"width": "800px" if flush else "784px"})
    if frame["display"] == "inline-grid":
        context["body_strut"] = True
    tags = [n["tag"] for n in nodes[i+1:]]
    if tags == ["div", "div"] and frame.get("overflow-x") == frame.get("overflow-y") == "hidden":
        if (frame.keys() - _FRAME - {"overflow-x", "overflow-y", "grid-auto-flow"} or
                any(s.keys() - {"selected", "width", "height", "background-color", "margin-left"}
                    for s in styles[i+1:])):
            raise ValueError("unsupported clipped panel")
        clean = {k: v for k, v in frame.items() if not k.startswith("overflow-")}
        row = diagram.request(nodes, [*styles[:i], clean, *styles[i+1:]], i, flush=flush)
        row["context"] = context | row["context"]
        return row, layers
    diagram.decorate(nodes[i], frame, context, True)
    css = boxes.template(frame)
    if set(tags) == {"span"}:
        children = []
        if frame.keys() - ahem_reference.METRICS:
            raise ValueError("unexpected text frame")
        for node, style in zip(nodes[i+1:], styles[i+1:], strict=True):
            if (style.keys() - ahem_reference.METRICS or style.get("display", "block") not in ("none", "block")
                    or node["parent"] != i or not node["text"].strip(reference.SPACE)):
                raise ValueError("unsupported span")
            box = boxes.text_run(node["text"], style)
            box["declarations"] = "display:" + style.get("display", "block")
            diagram.decorate(node, style, box, False)
            children.append(box)
        return case(nodes[i]["line"], "reftest", css, "item-display", context=context, children=children), layers
    if frame.keys() - _FRAME:
        raise ValueError("unsupported replaced item grid")
    if tags != ["svg"]:
        return _canvas(nodes, styles, i, context), layers
    leaf, style = nodes[-1], styles[-1]
    if (leaf["parent"] != i or leaf["text"].strip(reference.SPACE) or "viewbox" not in leaf
            or style.keys() - {"selected", "width", "height", "background-color"}
            or len(style.keys() & {"width", "height"}) != 1 or not layers):
        raise ValueError("expected empty ratio-only SVG above backdrop")
    source = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{leaf["viewbox"]}"></svg>'
    box = boxes.dimensions(style) | vector_images.vector(source)[0]
    diagram.decorate(leaf, style, box, False)
    return case(nodes[i]["line"], "reftest", css, "empty-svg-item", to=source,
                context=context, children=[box]), layers
