"""Paged Media host: automatic Grid breaks vs two independent page grids."""
from hashlib import sha256
import re

from . import pixels
from .parsing_cases import case
from .parsing_fixtures import Fixture, declarations, properties


PRINT = "grid-fragmentation-between-rows-001-print.tentative.html"
REFERENCE = "grid-fragmentation-between-rows-001-print-ref.tentative.html"
TALL = "firefox-bug-2063893-crash.html"
DIGESTS = {
    PRINT: "f8ec17ad5f8cd9fc9424276087f53152a88bfc3265bd56e68e43fa0f813f190b",
    REFERENCE: "09f14a3a8715067d98195d854a6bbf9f507f18f48cc49765941a68bd1df2c43c",
    TALL: "a33c8f8a6f3cf66e8f1604c0c3ce1f785bcb1c54b2275c967fb33825768075e7",
}


def _review(grid, name):
    path = grid / name
    if sha256(path.read_bytes()).hexdigest() != DIGESTS[name]:
        raise ValueError("unreviewed fragmentation host")
    return path


def column(grid):
    source = _review(grid, TALL).read_text(encoding="utf-8")
    columns, outer, inner = [properties(s) for s in re.findall(r'style="([^"]+)"', source)]
    start, end = inner["padding-block"].split()
    # Horizontal writing mode. Do not clamp the two percentages in Python.
    text = re.search(r'>(\w+)</span>', source)[1]
    return case(1, "crash", declarations(outer, ["display"]), "column-crash", "no crash", to=text,
                context=dict(available_width=784, column_count=int(columns["column-count"])),
                children=[dict(declarations=f"padding-top:{start};padding-bottom:{end}")],
                adaptation="native inline Grid, two-column balancing probe and atomic minimum")


def _document(path, separate, width, height):
    doc = Fixture(path)
    caption, *blocks = doc.stack[0].children
    if doc.rules != {":root": {"print-color-adjust": "exact"}} or len(blocks) != 1 + int(separate):
        raise ValueError("invalid print stylesheet or page count")

    def length(node, prop="height"):
        size = doc.style(node)[prop]
        if not size.endswith("vw" if prop == "width" else "vh"):
            raise ValueError("expected viewport-relative length")
        return int(size[:-2]) * (width if prop == "width" else height) / 100

    def item(node):
        leaf, = node.children
        if doc.style(node)["contain"] != "size" or doc.style(leaf)["background"] != "purple":
            raise ValueError("unexpected printed box")
        # A size-contained single block with one definite-size child at
        # its start edge. No text, collapsing margins, borders or padding.
        return dict(height=length(node), template=declarations(doc.style(node), ["contain"]),
                    children=[dict(height=length(leaf), width=length(leaf, "width"),
                                   fill_r=128, fill_g=0, fill_b=128)])

    grids = [dict(template=declarations(doc.style(block), ["display", "grid-template-columns"]),
                  new_page=doc.style(block).get("break-before") == "page",
                  children=[item(child) for child in block.children]) for block in blocks]
    if [b["new_page"] for b in grids] != ([False, True] if separate else [False]):
        raise ValueError("missing explicit page break")
    return caption.text.strip(), case(1, "reftest", property="print-grid", children=grids,
                                     context=dict(viewport_width=width, viewport_height=height,
                                                  indent=8, caption=length(caption)),
                                     underlying="separate" if separate else "continuous")


def requests(grid, ref):
    if ref != REFERENCE:
        raise ValueError("unknown print reference")
    test, match = _review(grid, PRINT), _review(grid, ref)
    rows = []
    for width, height in [(800, 600), (600, 800)]:
        label, row = _document(test, False, width, height)
        title, target = _document(match, True, width, height)
        if not label or label != title or row["context"] != target["context"]:
            raise ValueError("different printed captions")
        row.update(reference_case=target, reference=ref,
                   adaptation="caption-relative Grid fragmentation; two opaque print pages")
        rows.append(row)
    return rows


def compare(case, value, references):
    from .reftest_paint import paint
    try:
        if len(references) != 1 or references[0][0] != "ok":
            raise ValueError("missing print reference")
        width = case["context"]["viewport_width"]
        height = case["context"]["viewport_height"]
        actual, expected = value.split("|"), references[0][1].split("|")
        if len(actual) != 2 or len(expected) != 2:
            raise ValueError("expected exactly two pages")
        pages = []
        for left, right in zip(actual, expected, strict=True):
            got, wanted = paint(left), paint(right)
            if len(wanted) != 2 or not pixels.compare([], wanted, width, height)["differing_pixels"]:
                raise ValueError("missing printed reference boxes")
            pages.append(dict(pixels.compare(got, wanted, width, height), actual=got, expected=wanted))
        differences = sum(page["differing_pixels"] for page in pages)
        return dict(status="failed" if differences else "passed", pages=pages, differing_pixels=differences)
    except ValueError as error:
        return dict(status="failed", error=str(error))
