"""Document scroll replay with an independent fixed table or block reference."""
from hashlib import sha256

from . import cascade, diagram, grid_panels, reference, viewport
from .reftest_header import DiagramFixture, stylesheet

BORDER = "grid-items/grid-item-border-overflow-paint-001.html"
TABLE = "grid-items/grid-item-overflow-paint-001.html"
HASHES = {BORDER: ("1dcd212ba0ae4ee4ec7b9b50f13dd4607f411ee2addee65798541a538d5a623f",
                   "945d9be0b5b2f4c5018c7b276e72c55e7499020386e3d6cd1bd928332385ce86"),
          TABLE: ("c480e180faf2d020e71b4028e5058a309c620763ae3b518c288d8b164df4325c",
                  "d206216b50577a35d85e03248b2136db7644eb58e353036b22f04c1b797ad935")}
BLOCK = {"selected", "width", "height", "background-color"}


class _Table(DiagramFixture):
    tags = DiagramFixture.tags | {"table", "tr", "td"}

    def handle_starttag(self, tag, attrs):
        super().handle_starttag(tag, attrs)
        if tag == "table":
            if dict(attrs) != {"cellpadding": "0", "cellspacing": "0", "border": "0"}:
                raise ValueError("nonzero table decoration")
            self.nodes[-1]["attrs"].update(attrs)


def _source(path, grid, digest):
    if sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError("unreviewed window scroll script or table structure")
    f = _Table(path, grid)
    if f.stack or f.special or f.loose_text:
        raise ValueError("incomplete window scrolling diagram")
    return dict(selector="*", nodes=f.nodes, css=stylesheet(f.css), check_wrapper=True)


def _children(nodes, styles):
    groups = [[] for _ in nodes]
    for i, (n, s) in enumerate(zip(nodes, styles, strict=True)):
        if n["text"].strip(reference.SPACE) or (i and n["parent"] < 0):
            raise ValueError("unexpected table text or sibling")
        if i:
            groups[n["parent"]].append(i)
        if n["tag"] == "div":
            if s.keys() - {"float"} != BLOCK or s.get("float") not in (None, "left"):
                raise ValueError("non-block table cell contents")
        elif (s.get("display") != {"table": "table", "tr": "table-row", "td": "table-cell"}[n["tag"]]
              or s.keys() - {"display", "box-sizing", "selected", "vertical-align"}):
            raise ValueError("decorated table cell")
    return groups


def _table(nodes, styles):
    groups = _children(nodes, styles)
    y, width, layers = 0, None, []
    for row in groups[0]:
        x, height = 0, None
        for cell in groups[row]:
            leaves = [styles[i] for i in groups[cell]]
            if not leaves or len({s.get("float") for s in leaves}) != 1:
                raise ValueError("mixed table-cell flow")
            horizontal = "float" in leaves[0]
            u = v = 0
            for s in leaves:
                w, h = (reference.length(s[k]) for k in ("width", "height"))
                layers += reference.frame(s, x + (u if horizontal else 0), y + (0 if horizontal else v),
                                          w, h, [0]*4)
                u, v = (u+w, max(v,h)) if horizontal else (max(u,w), v+h)
            if height not in (None, v):
                raise ValueError("unknown table cell alignment")
            height, x = v, x+u
        if width not in (None, x) or not height:
            raise ValueError("nonuniform table row")
        width, y = x, y+height
    return width, y, layers


def _blocks(nodes, styles, ref, css):
    if (len(nodes) != 3 or len(ref) != 4 or nodes[-1]["text"] != ref[-1]["text"] or
            any(t[-1]["parent"] != -1 or s[-1] != {"selected": True} for t,s in ((nodes, styles),(ref, css)))
            or any(s.keys() != BLOCK for s in css[:-1])):
        raise ValueError("unpaired scroll caption")
    # The caption follows an equal-height block on both sides. Matching
    # that advance also preserves the caption's scrolled position.
    w, h = (reference.length(css[0][k]) for k in ("width", "height"))
    paint = reference.rectangles(ref[:-1], css[:-1])
    row = diagram.request(nodes[:-1], styles[:-1], 0)
    # window.scrollTo(0, 300) then onload scrollBy(0, -150). The 1000px
    # body fits both positions without clamping in the 600px viewport.
    offset = dict(shift_x=8, shift_y=8-(300-150))
    clip = [800, 600]
    return row | dict(property="grid-panel", panel_offset=offset, clip=clip, expected_frame=[w,h],
                      expected_rectangles=grid_panels._place(dict(panel_offset=offset, clip=clip), paint))


def pair(grid, name, ref, browser):
    inputs = [_source(grid/p, grid, digest) for p,digest in zip((name, ref), HASHES[name], strict=True)]
    a, b = cascade.computed_styles(inputs, browser)
    if viewport.origin(a, diagram=True) is not False or viewport.origin(b, diagram=True) is not False:
        raise ValueError("unexpected window scroll origin")
    nodes, other = [f["nodes"] for f in inputs]
    if name == BORDER:
        row = _blocks(nodes, a, other, b)
    else:
        row = diagram.request(nodes, a, 0)
        sw, sh, paint = _table(other, b)
        # scrollTo is relative to the page, eight pixels before the
        # diagram. Neither scroll clamp binds within this giant table.
        x, y = 400-8, 475-8
        if x+800 >= sw or y+600 >= sh:
            raise ValueError("ambiguous table scroll clamp")
        row["context"].update(clip_width=800, clip_height=600, scroll_left=x, scroll_top=y)
        panel = dict(panel_offset=dict(shift_x=-x, shift_y=-y), clip=[800,600])
        row.update(property="grid-scroll-offset", expected_frame=[800,600,0,0,800,600,sw,sh,0,0,0,x,y],
                   expected_rectangles=grid_panels._place(panel, paint))
    return row | dict(reference=ref, viewport_profile="overlay")
