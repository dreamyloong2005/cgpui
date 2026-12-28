"""Compare image error boxes at the actual pinned (absent) relative URL."""
import re
import subprocess

from . import boxes, corpus, lanes_position
from .reftest_header import DiagramFixture, stylesheet

PATH = re.compile(r"grid-lanes/track-sizing/auto-repeat/(?:column-auto-repeat-027|row-auto-repeat-025|"
                  r"intrinsic-auto-repeat/(?:row|column)-auto-repeat-auto-026)\.html")
URL = "resources/pink-image.png"
HINTS = {"width": "113", "height": "120"}


class MissingResource(DiagramFixture):
    def replaced(self, tag, data, safe):
        if tag != "img" or data != HINTS | {"src": URL}:
            raise ValueError("unexpected auto-repeat image attributes")
        safe.update(HINTS)
        return None


def source(path, grid):
    # The pink image in grid-lanes/resources is NOT at these URLs.
    # A partial checkout or read error must not count as a broken asset.
    target = path.parent / URL
    root = grid.parents[1]
    try:
        tree_entry = corpus.git(root, "--no-replace-objects", "--no-lazy-fetch", "ls-tree",
                                corpus.REV, "--", target.relative_to(root).as_posix())
    except subprocess.CalledProcessError as exc:
        raise ValueError("unverified auto-repeat resource") from exc
    if tree_entry or target.exists() or target.is_symlink():
        raise ValueError("expected an absent auto-repeat resource")
    f = MissingResource(path, grid)
    if (f.stack or f.special or f.executable or f.loose_text or any(f.document_attrs.values()) or
            [n["tag"] for n in f.nodes] != ["div"]+["img"]*6 or
            [n["parent"] for n in f.nodes] != [-1]+[0]*6 or any(n["text"].strip() for n in f.nodes)):
        raise ValueError("unexpected auto-repeat asset tree")
    for n in f.nodes[1:]:
        del n["image"]
    return dict(nodes=f.nodes, css=stylesheet(f.css), check_wrapper=True, selector="*", images={})


def _request(nodes, styles, lane):
    root = styles[0]
    allowed = {"display", "width", "height", "grid-auto-flow", "grid-template-rows", "grid-template-columns",
               "column-gap", "row-gap", "fit-tolerance", "selected"}
    if (root.keys() - allowed or root["display"] != ("grid-lanes" if lane else "grid") or
            root.get("fit-tolerance") != ("0px" if lane else None)):
        raise ValueError("nontransparent or ambiguous auto-repeat grid")
    row = lanes_position.root_case(nodes[0], root)
    if lane:
        row["declarations"] += ";fit-tolerance:0px"
        row["context"]["native_lane_frame"] = True
    axis = "height" if "grid-template-rows" in root else "width"
    fixed = {"width": "113px", "height": "120px"}
    base = {"aspect-ratio": "auto 113 / 120", "overflow-x": "clip", "overflow-y": "clip", "selected": True}
    for s in styles[1:]:
        if s not in (base | fixed, base | {axis: "100%"}):
            raise ValueError("unmatched image fallback")
        row["children"].append(boxes.dimensions(s))
    return row


def pair(nodes, styles, ref, css, name):
    if (styles[1:] != css[1:] or any(n["attrs"] != HINTS for n in nodes[1:]+ref[1:]) or
            ("grid-template-rows" in styles[0]) != ("grid-template-rows" in css[0])):
        raise ValueError("different broken image sizes")
    left = _request(nodes, styles, True)
    right = _request(ref, css, False)
    return left | dict(reference=name, reference_case=right, absent_resource=URL)


def compare(row, actual, target):
    # The only observable paint comes from six equal error placeholders.
    # The transparent row hosts even declare different widths. Check those
    # widths independently, then compare every unrounded child rectangle.
    for request, boxes in ((row, actual), (row["reference_case"], target)):
        if (len(boxes) != 7 or boxes[0][:2] != [0, 0] or boxes[0][2] != request["context"]["width"] or
                any(min(b[2:]) <= 0 for b in boxes) or len({tuple(b[:2]) for b in boxes[1:]}) != 6):
            raise ValueError("incomplete or empty native image boxes")
    different = sum(a != b for a, b in zip(actual[1:], target[1:], strict=True))
    different += actual[0][3] != target[0][3]
    return dict(status="failed" if different else "passed", differing_boxes=different, actual=actual,
                expected_boxes=target, comparison="exact broken-image geometry, verified absent resource")
