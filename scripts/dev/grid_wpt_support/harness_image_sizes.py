"""Resolved tracks and CSS pixel sizes for Grid's image automatic-minimum probes."""
from hashlib import sha256
import re

from .boxes import dimensions, root_box
from .definition_sources import Statements
from .harness_boxes import grid_style
from .harness_sources import Source
from .parsing_cases import TRACKS, case

# Reviewed helper contains six string assert_equals calls on the supplied
# grid and image IDs, then setup({explicit_done:true}). Arguments are read
# separately; no values from the expected results enter a native request.
HELPER = "ff4e7fbbf6d93fab697080fdbffde981cd80cf657a5f6b2bf9c90a7fbbeccacc"


def _checks(line, index, width, height):
    for key, text in (("width", width), ("height", height)):
        if not re.fullmatch(r"(0|[1-9]\d*)px", text):
            raise ValueError("expected serialized integer CSS pixels")
        yield dict(index=index, key=key, value=int(text[:-2]), authored=text[:-2],
                   line=line, mode="css")


def _cases(doc, line, grid_id, img_id, w, h, columns, rows, iw, ih):
    grid, img = doc.ids[grid_id], doc.ids[img_id]
    style = doc.style(grid, {"display", "grid-template-rows", "grid-template-columns", "font",
                             "width", "height", "justify-content"})
    if (doc.nodes[grid]["parent"] != -1 or style.get("display") != "inline-grid" or
            doc.nodes[img]["tag"] != "img" or img not in doc.children[grid]):
        raise ValueError("unexpected image grid structure")
    children = []
    for n in doc.children[grid]:
        node = doc.nodes[n]
        if doc.children[n] or (n != img and node["tag"] != "span"):
            raise ValueError("unknown sibling in image probe")
        child = dimensions(doc.style(n, {"background", "width", "height"}))
        if n == img:
            # Only pass intrinsic PNG dimensions, never a derived ratio or size.
            for key in ("image_width", "image_height"):
                child[key] = node["image"][key]
        children.append(child)
    query = dict(context=root_box(style, {}), children=children)
    for prop, value in zip(TRACKS, (columns, rows), strict=True):
        yield case(line, "resolved", grid_style(style), prop, value, **query)
    index = 1 + doc.children[grid].index(img)
    checks = [*_checks(line, 0, w, h), *_checks(line, index, iw, ih)]
    yield case(line, "geometry", grid_style(style), checks=checks, **query)


def extract(path):
    doc = Source(path, onload="document.fonts.ready.then(() => { runTests(); })")
    helper, sep, program = doc.code.partition("function runTests() {")
    if not sep or sha256(helper.encode()).hexdigest() != HELPER:
        raise ValueError("unexpected image checks")
    script = Statements(program, doc.line + helper.count("\n"))
    while script.take("checkGridSizeTracksAndImageSize"):
        line = script.lines[script.pos - 1]
        script.expect("(")
        args = script.sequence(")")
        script.expect(";")
        if len(args) != 8 or not all(isinstance(s, str) for s in args):
            raise ValueError("expected eight literal image probe arguments")
        yield from _cases(doc, line, *args)
    script.expect("done();}")
    if script.pos != len(script.tokens):
        raise ValueError("extra statements after image checks")
