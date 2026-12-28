"""Nested block contributions: retained paragraphs and replaced elements."""
from hashlib import sha256
import re

from . import boxes, fixtures, glyph_paint, images
from .harness_sources import declarations
from .parsing_cases import case

TEXT = "grid-relayout-with-nested-grid.html"
IMAGE = "nested-grid-item-block-size-001.html"
SOURCES = {
    TEXT: "9994b68ecc3acbef3a41e2ea008db1849d50f1477a6ac75d6179c238405ab5f3",
    "grid-relayout-with-nested-grid-ref.html": "43c6d41fa4590814b0cb35b77461e54d8a5d3730c94988c057faa809f1f6b25c",
    IMAGE: "def8fcffa925e41a4faff7065cd374245320a538dc4f4b48342c033dfb34c979",
    "nested-grid-item-block-size-001-ref.html": "de4bb0f64d2fa37711062f15634ca542499e48f90cdfc2512ab7acdbdf010c3f",
}


class Document(fixtures.Fixture):
    tags = fixtures.TAGS | {"ul", "li"}

    def replaced(self, tag, data, safe):
        image = images.replaced(self, tag, data, safe)
        if image.keys() != {"image_width", "image_height", "texels"}:
            raise ValueError("expected opaque RGB source")
        return dict(bitmap_width=image["image_width"], bitmap_height=image["image_height"],
                    declarations=sha256(bytes.fromhex(image["texels"])).hexdigest())


def _request(grid, name, text, test):
    path = grid / name
    if sha256(path.read_bytes()).hexdigest() != SOURCES.get(name):
        raise ValueError("unreviewed block wrapper or mutation")
    doc = Document(path, grid)
    nodes = doc.nodes
    tags = ["div", "p"] if text else ["li", "img"]
    if test:
        tags[1:1] = ["div", "div"]
    tags.insert(0, "div" if text else "ul")
    if (doc.stack or doc.loose_text or [n["tag"] for n in nodes] != tags or
            any(n["parent"] != i-1 for i, n in enumerate(nodes)) or
            len(doc.scripts) != int(text and test)):
        raise ValueError("unexpected nested Grid content")
    sheet, = doc.css
    outer, inner = map(declarations, re.findall(r"\{([^{}]+)\}", sheet))
    line = nodes[0]["line"]
    if text:
        width, stroke = inner.pop("border").split()
        if stroke != "solid" or inner.pop("overflow-wrap") != "break-word":
            raise ValueError("unexpected nested paragraph")
        paragraph = glyph_paint.label(nodes[-1]["text"], {})
        paragraph.update(margin_top=paragraph["text_em"], margin_bottom=paragraph["text_em"])
        border = {"border_" + k: boxes.px(width) for k in ("top", "bottom", "left", "right")}
        return case(line, "reftest", boxes.template(outer), "model-nested-text",
                    context=dict(available_width=784), to=boxes.template(inner),
                    underlying="append" if test else "direct",
                    children=[border | dict(stroke_r=0, stroke_g=0, stroke_b=0), paragraph])
    ctx = nodes[-1]["image"]
    block = inner["block-size"]
    ratio = inner["aspect-ratio"]
    if test:
        # Let the native CSS parser resolve vw and transfer the image's
        # preferred ratio. Neither dimension is copied from the reference.
        return case(line, "reftest", boxes.template(outer), "model-nested-image",
                    context=ctx | dict(viewport_width=800, viewport_height=600, available_width=784),
                    to=nodes[-2]["attrs"]["style"], underlying=f"height:{block};aspect-ratio:{ratio}")
    numerator, denominator = map(float, ratio.split("/"))
    height = float(block.removesuffix("vw")) * 800 / 100
    return case(line, "reftest", "", "bitmap-reference",
                context=ctx | dict(height=height, width=height*numerator/denominator))


def pair(grid, name, ref):
    text = name == TEXT
    test = _request(grid, name, text, True)
    target = _request(grid, ref, text, False)
    if not text and any(test["context"][k] != target["context"][k]
                        for k in ("bitmap_width", "bitmap_height", "declarations")):
        raise ValueError("different source bitmaps")
    return test | dict(reference=ref, reference_case=target)
