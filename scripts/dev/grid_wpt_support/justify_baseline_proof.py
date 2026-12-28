"""Independent absolute first-baseline witness for the Ahem inline-grid panels."""
from hashlib import sha256

TEST = "alignment/grid-baseline-justify-001.html"
REF = "alignment/references/grid-baseline-justify-001-ref.html"
PIN = {
    TEST: "101dcaab1058f7275e9e0a51dd3670003f15ab8f0ef8f92338ad597ae232efa7",
    REF: "de1432dd90cae450afa79fa15e832ab1949ba5a6ee21564b7f6ed4774eb747a8",
}
SPEC = "https://www.w3.org/TR/css-align-3/#baseline-values"
POSITION = "https://www.w3.org/TR/css-position-3/#abspos-auto-size"
WIDTH, HEIGHT, EDGE, BORDER = 96, 80, 3, 10
FONT = (20, 40, 10, 10)
LINES = (3, 1, 1, 1)
INSETS = (dict(right=16), dict(top=20, right=0), dict(top=60, right=24),
          dict(bottom=0, left=0, right=0, height=10))


def _reviewed(grid):
    return all((grid / path).is_file() and sha256((grid / path).read_bytes()).hexdigest() == digest
               for path, digest in PIN.items())


def absolute_panel():
    """Check the extracted tree against the declarations and text at the pin."""
    frame = dict(width=WIDTH, height=HEIGHT, em=20, stroke_r=192, stroke_g=192, stroke_b=192,
                 border_top=EDGE, border_left=EDGE, border_bottom=EDGE, border_right=EDGE)
    children = []
    for i, (em, lines, insets) in enumerate(zip(FONT, LINES, INSETS, strict=True)):
        child = dict(declarations="justify-self:baseline;writing-mode:vertical-rl",
                     absolute=True, vertical=True, vertical_rl=True, sideways=False,
                     border_right=BORDER, border_left=BORDER, padding_right=BORDER, padding_left=BORDER,
                     stroke_r=0, stroke_g=0, stroke_b=0, min_content=em, max_content=em,
                     space_width=em, line_height=em, **insets)
        if i != 3:  # p, p, p ; p ; p ; NBSP
            child.update(glyph_r=255, glyph_g=165, glyph_b=0, ahem_descender=True)
        for word in range(2*lines - 1):
            child[f"word_{word}"] = -2 if word % 2 else em
        children.append(child)
    return dict(kind="reftest", property="grid-panel", expected=[], context=frame, children=children,
                declarations="display:inline-grid;grid-template-rows:repeat(4, max-content)")


def _paint(baseline):
    """Independently build the test or reference: no native geometry as input."""
    w, h = WIDTH+2*EDGE, HEIGHT+2*EDGE
    silver, black, orange = [192]*3, [0]*3, [255, 165, 0]
    ink = [[0, 0, w, EDGE, *silver], [w-EDGE, EDGE, EDGE, HEIGHT, *silver],
           [0, h-EDGE, w, EDGE, *silver], [0, EDGE, EDGE, HEIGHT, *silver]]
    for i, (em, lines, insets) in enumerate(zip(FONT, LINES, INSETS, strict=True)):
        # Position §4.1: definite opposing insets stretch the non-replaced
        # normal reference. The test instead uses the fit-content width.
        width = em*lines + 2*BORDER
        if "left" in insets and not baseline:
            width = WIDTH - insets["left"] - insets["right"]
        # Position §5, Align §4.2: the first three have one auto inset;
        # the fourth's safe self-start is right for vertical-rl.
        right = EDGE + WIDTH - insets["right"]
        top = EDGE + (HEIGHT-em-insets["bottom"] if "bottom" in insets else insets.get("top", 0))
        ink.extend([[right-BORDER, top, BORDER, em, *black], [right-width, top, BORDER, em, *black]])
        if i != 3:
            for j in range(1, lines+1):
                ink.append([right-BORDER-j*em, top, em/5, em, *orange])
    return [w, h], ink, [right-width, top, width, em]


def verify(grid, checks):
    proofs = {}
    for c in checks:
        if (c.get("file") != TEST or c.get("reference") != REF or c.get("status") != "failed"
                or any(c.get(k) != v for k, v in absolute_panel().items()) or not _reviewed(grid)):
            continue
        frame, actual, box = _paint(True)
        other, expected, target = _paint(False)
        # The two right borders coincide. Only the disjoint left border
        # strips differ. No in-flow child: the exported baseline is the
        # synthesized bottom border edge.
        difference = dict(x=target[0], y=target[1], actual=[255]*3, expected=[0]*3)
        strict = dict(frame=[*frame, frame[1]], expected_frame=other, comparison_scale=1,
                      actual=actual, expected_rectangles=expected, first_difference=difference,
                      differing_pixels=2*BORDER*box[3])
        if (any(c.get(k) != v for k, v in strict.items()) or "id" not in c or
                c.keys() - strict.keys() - absolute_panel().keys() -
                {"id", "line", "reference", "file", "panel_index", "status"}):
            continue
        proofs[c["id"]] = dict(rule="absolute-first-baseline-fallback", spec=SPEC,
                               sizing_spec=POSITION, note="docs/grid-justify-baseline.md",
                               test_border_box=box, reference_border_box=target,
                               comparison="all frame edges, Ahem ink, borders and pixel differences")
    return proofs
