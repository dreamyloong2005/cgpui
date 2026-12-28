"""Grid §10.2 plus CSS Position §3.5.1 and CSS Align §4.4.1.2.

The two pinned proposals use the static-position rectangle for overflow
fallback. The published rules use the inset-modified containing block.
Reconstruct both panels and compare every input and drawing operation.
"""
from hashlib import sha256

from . import float_diagrams

PREFIX = "abspos/grid-abspos-staticpos-align-self-safe-outer-cb-00"
PIN = {
    PREFIX + "1.tentative.html": "6055886a1b9d753cced96e5f599491a7e44e3293d66f429c2a91dccd0c38bddc",
    PREFIX + "2.tentative.html": "58d1f60fe4505c92a50845056fbe62bae5be195df18a21372fd75aeeeee68f21",
}


def safe_axis(cb, start, extent, size, align):
    """Origin and IMCB in logical coordinates, for a static center inside the CB."""
    end = start + extent
    if align == "center":
        mid = (start + end) / 2
        if not 0 <= mid <= cb:
            raise ValueError("unreviewed static center")
        half = min(mid, cb-mid)
        lo, hi = mid-half, mid+half
        target = mid - size/2
    elif align == "start":
        lo, hi, target = start, cb, start
    elif align == "end":
        lo, hi, target = 0, end, end-size
    else:
        raise ValueError("unexpected alignment")
    low, high = min(lo, 0), max(hi, cb)
    if size <= hi-lo:
        position = target
    elif size <= high-low:
        position = min(max(target, low), high-size)
    else:
        position = low
    return position, [lo, hi]


def _border(x, y, w, h, edge, color):
    return [[a, b, c, d, *color] for a, b, c, d in (
        (x, y, w, edge), (x+w-edge, y+edge, edge, h-2*edge),
        (x, y+h-edge, w, edge), (x, y+edge, edge, h-2*edge))]


def _geometry(second, vertical):
    # Review the horizontally oversized end/center subject and the
    # two safe-start subjects, including the vertical-rl reflection.
    if vertical and not second:
        raise ValueError("outside reviewed layout")
    cw, ch = (50, 25) if second else (200, 25)
    w, h = (50, 50) if second else (45, 35)
    margin = 5 if second else 0
    gx = cw - 34 - margin if vertical else margin
    gy = margin
    left, ix = safe_axis(cw, margin+2, 30, w, "start" if second else "end")
    top, iy = safe_axis(ch, margin+3, 25, h, "start" if second else "center")
    # Reference 1 supplies explicit left/top. Reference 2 uses ordinary
    # static start alignment in the content box, not safe start.
    ref_x, ref_y = (margin+2, margin+3) if second else (0, 6)
    physical = lambda pos: cw-pos-w if vertical else pos
    return (cw, ch, w, h, gx, gy, [physical(left), top], [physical(ref_x), ref_y], ix, iy)


def panel(name, vertical, index):
    second = name == PREFIX+"2.tentative.html"
    cw, ch, w, h, gx, gy, at, ref_at, _, _ = _geometry(second, vertical)
    backdrop = _border(64, 64, cw+6, ch+6, 3, [0,0,255])
    x, y = 67+gx, 67+gy
    context = dict(width=30, height=25, shift_x=x, shift_y=y, padding_top=2, padding_bottom=2,
                   padding_left=1, padding_right=1, border_top=1, border_bottom=1, border_left=1,
                   border_right=1, stroke_r=0, stroke_g=0, stroke_b=0, fill_r=255, fill_g=255, fill_b=0)
    css = "display:grid;grid-template-columns:2px 20px 2px;grid-template-rows:3px 14px 3px"
    if vertical:
        css += ";writing-mode:vertical-rl"
    common = dict(kind="reftest", declarations=css, property="", expected=[], context=context, backdrop=backdrop)
    area = "grid-column-start:2;grid-column-end:3;grid-row-start:2;grid-row-end:3"
    child = dict(absolute=True, width=w, height=h, cb_x=-gx, cb_y=-gy, cb_width=cw, cb_height=ch,
                 fill_r=0, fill_g=128, fill_b=128)
    ref = dict(child, declarations=area)
    if not second:
        ref.update(left=0, top=6)
    subject = dict(child, declarations=area + (";align-self:safe start;justify-self:safe start" if second
                                                else ";align-self:safe center;justify-self:safe end"))
    shared = backdrop + [[x,y,34,31,255,255,0]] + _border(x,y,34,31,1,[0,0,0])
    def paint(position):
        return shared + [[67+position[0], 67+position[1], w, h, 0,128,128]]
    comparison = float_diagrams.compare(paint(at), paint(ref_at))
    return dict(common, id=index, file=name, line=46 if vertical else 47, children=[subject],
                positioned_tile=int(not vertical), reference=name.replace(".tentative.", "-ref."),
                reference_case=dict(common, children=[ref], line=(39 if vertical else 40) if second else 41),
                **comparison)


def verify(grid, checks):
    proofs = {}
    for c in checks:
        name = c.get("file")
        if name not in PIN or c["status"] != "failed":
            continue
        second = name == PREFIX+"2.tentative.html"
        vertical = c.get("positioned_tile") == 0
        if (vertical and not second) or c != panel(name, vertical, c["id"]):
            continue
        if sha256((grid/name).read_bytes() + b"\0" + (grid/c["reference"]).read_bytes()).hexdigest() != PIN[name]:
            continue
        *_, at, ref_at, ix, iy = _geometry(second, vertical)
        proofs[c["id"]] = dict(rule="safe-abspos-overflow-limit",
                               spec="https://www.w3.org/TR/css-align-3/#overflow-values",
                               position="https://www.w3.org/TR/css-position-3/#resolving-insets",
                               issue="https://github.com/w3c/csswg-drafts/issues/11934",
                               imcb_from_start=[ix, iy], actual_xy=at, reference_xy=ref_at)
    return proofs
