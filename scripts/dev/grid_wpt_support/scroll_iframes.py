"""Isolate inert srcdoc viewports; no browser frames or scripts are loaded."""
from pathlib import Path
import re
from tempfile import TemporaryDirectory

from . import cascade, diagram, grid_panels, reference
from .reftest_header import DiagramFixture, stylesheet

NAMES = {"grid-model/grid-painting-rtl-001.html",
         "grid-items/grid-item-margin-box-overflowing-grid-area-paint-001.html",
         "grid-items/grid-item-overflow-offscreen-painting-001.html"}
BLOCK = {"width", "height", "selected"}
PADDING = {"padding-"+d for d in reference.SIDES}


class _Frames(DiagramFixture):
    tags = DiagramFixture.tags | {"iframe"}

    def handle_starttag(self, tag, attrs):
        if tag == "iframe":
            data = dict(attrs)
            if (len(attrs) != 3 or data.keys() != {"height", "width", "srcdoc"} or not data["srcdoc"]
                    or any(not re.fullmatch(r"[1-9]\d{1,2}px", data[k] or "") for k in ("width", "height"))):
                raise ValueError("unexpected iframe attributes")
            space = self._top_space
            self._top_space = False
        super().handle_starttag(tag, attrs)
        if tag == "iframe":
            self.nodes[-1].update(space=space, srcdoc=data["srcdoc"],
                                  viewport=[reference.length(data[k]) for k in ("width", "height")])


def _outer(grid, name):
    source = _Frames(grid / name, grid)
    if (source.css or source.executable or source.stack or source.special or source.loose_text
            or any(source.document_attrs.values())):
        raise ValueError("unexpected iframe document wrapper")
    header, frames = [], []
    for n in source.nodes:
        if n["parent"] != -1 or n["attrs"] or "image" in n:
            raise ValueError("expected unstyled top-level frames")
        if not frames and n["tag"] == "p":
            header.append(n["text"])
        elif n["tag"] == "iframe" and not n["text"].strip(reference.SPACE):
            frames.append(n)
        else:
            raise ValueError("unsupported iframe sibling or fallback")
    if not 1 <= len(frames) <= 8:
        raise ValueError("unsupported iframe count")
    return (header, [(n["space"], n["viewport"]) for n in frames]), frames


class _Child(DiagramFixture):
    def sheet(self, href):
        raise ValueError("external iframe CSS")

    def replaced(self, tag, data, safe):
        raise ValueError("unsupported iframe resource")


def _inner(path, src):
    path.write_text(src, encoding="utf-8")
    f = _Child(path, path.parent)
    if (f.executable or f.special or f.stack or f.loose_text or any(f.document_attrs.values()) or
            any(n["tag"] != "div" or n["text"].strip(reference.SPACE) for n in f.nodes)):
        raise ValueError("expected a complete text-free document")
    css = stylesheet(f.css)
    if not f.nodes:
        # A sentinel is used only for reading the body canvas color, and
        # only when the document has no other selectors or declarations.
        if not re.fullmatch(r"\s*body\s*{\s*background:\s*[a-z]+;\s*}\s*", css):
            raise ValueError("unknown empty frame")
        f.nodes.append(dict(tag="div", attrs={}, parent=-1, text="", line=1, sentinel=True))
    return dict(selector="*", nodes=f.nodes, css=css, images={}, check_wrapper=True)


def _canvas(styles, w, h):
    doc, body = styles[0].pop("wrapper")
    if doc or body.keys() - {"background-color", "overflow-x", "overflow-y"} or any(
            body.get("overflow-"+axis) not in (None, "hidden") for axis in "xy"):
        raise ValueError("unexpected iframe body layout")
    return reference.frame(body, 0, 0, w, h, [0]*4)


def _block(nodes, css, w, h):
    canvas = _canvas(css, w, h)
    root = css[0]
    if nodes[0].get("sentinel") and canvas and root == {"selected": True}:
        return canvas
    if canvas or not BLOCK <= root.keys():
        raise ValueError("missing independent block dimensions")
    width, height = (reference.length(root[k]) for k in ("width", "height"))
    if len(css) == 1 and root.keys() == BLOCK | {"margin-left", "background-color"}:
        return reference.frame(root, 8+reference.length(root["margin-left"]), 8, width, height, [0]*4)
    if (root.get("position") != "relative" or root.keys() - BLOCK - PADDING - reference.BORDER - {"position"}
            or len(css) < 2):
        raise ValueError("unsupported iframe reference")
    border = [reference.length(root.get("border-"+k+"-width", "0px")) for k in reference.SIDES]
    t, r, b, l = [reference.length(root.get("padding-"+k, "0px")) for k in reference.SIDES]
    paint = reference.frame(root, 8, 8, width+l+r+border[1]+border[3], height+t+b+border[0]+border[2], border)
    for n, s in zip(nodes[1:], css[1:], strict=True):
        if (n["parent"] != 0 or s.get("position") != "absolute"
                or s.keys() != BLOCK | {"position", "left", "background-color"}):
            raise ValueError("expected absolute reference with static vertical origin")
        x = 8+border[3]+reference.length(s["left"])
        paint += reference.frame(s, x, 8+border[0]+t, reference.length(s["width"]),
                                 reference.length(s["height"]), [0]*4)
    return paint


def _panel(tree, styles, ref, css, w, h):
    canvas = _canvas(styles, w, h)
    root = dict(styles[0])
    if (root.get("display") != "grid" or root.keys() - BLOCK - PADDING - reference.BORDER -
            {"display", "grid-template-columns", "grid-template-rows", "direction", "margin-left", "margin-top"}
            or any(n["parent"] == -1 for n in tree[1:]) or not (16 < w <= 800 and 16 < h <= 600)):
        raise ValueError("expected a single horizontal iframe Grid")
    dx, dy = (reference.length(root.get("margin-"+k, "0px")) for k in ("left", "top"))
    if dx > 0 or dy > 0 or dx and "width" in root:
        raise ValueError("unexpected iframe Grid margin")
    if dx:
        root["width"] = f"{w-16-dx}px"
    root.pop("margin-left", None)
    root.pop("margin-top", None)
    # Headless overlay-scrollbar viewport at its initial scroll origin.
    # Clip only after Grid has painted all its out-of-view descendants.
    row = diagram.request(tree, [root, *styles[1:]], 0, parent={"width": f"{w-16}px"})
    target = _block(ref, css, w, h)
    return row | dict(property="grid-panel", backdrop=canvas, clip=[w, h],
                      panel_offset=dict(shift_x=8+dx, shift_y=8+dy),
                      expected_rectangles=grid_panels._place(dict(clip=[w, h]), target))


def collect(grid, name, ref, browser):
    shell, frames = _outer(grid, name)
    other, targets = _outer(grid, ref)
    if shell != other:
        raise ValueError("different iframe captions, positions or viewport sizes")
    with TemporaryDirectory(prefix="cgpui-srcdoc-") as folder:
        inputs = [_inner(Path(folder)/"inert.html", f["srcdoc"]) for f in frames+targets]
    css = cascade.computed_styles(inputs, browser)
    rows = []
    for i, frame in enumerate(frames):
        j = i + len(frames)
        row = _panel(inputs[i]["nodes"], css[i], inputs[j]["nodes"], css[j], *frame["viewport"])
        rows.append(row | dict(line=frame["line"], reference=ref, panel_index=i, viewport_profile="overlay"))
    return rows
