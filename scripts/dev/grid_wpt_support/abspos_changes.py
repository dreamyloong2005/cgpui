"""Reviewed absolute-context mutations and strictly contained replaced boxes."""
from hashlib import sha256

from . import boxes, diagram, glyph_paint, protocol, reference
from .reftest_header import DiagramFixture, stylesheet

SWAP = "abspos/absolute-positioning-changing-containing-block-001.html"
CHANGE = "abspos/grid-item-absolute-positioning-dynamic-001.html"
INSERT = "abspos/grid-abspos-sibling-of-anonymous-grid-item-001.html"
CONTAIN = "abspos/grid-positioned-item-dynamic-change-005.html"
DIRECT = "abspos/positioned-grid-items-023.html"
NESTED = "abspos/positioned-grid-descendants-017.html"
HASHES = {
    SWAP: "0eaeb9bd2a02c0990eafff5198461a12e1de12dd0153b5ec715c96bf1119c07a",
    CHANGE: "1b7fec94e3aab37ebcaa87078b367fa8d39b5d082e81113e1cd517a3b6651ccc",
    INSERT: "9ce144824533d892232fbd4f34fbec329524b51ca58ddaff0aa0c154fc20c153",
    CONTAIN: "67f52173f86e37ea91411967c10bdba97f6090e47b5d622078322497cf4e404b",
    DIRECT: "8e0f903c7c78d85bbe1075c41c5b565de06c7e992a64795a9fb581ea2f879b6e",
    NESTED: "321651b357c2e02d469c8d15bbfd1b4b79cc09a9d7ce53fc3c550a9604cf4606",
}
BLOCK = {"width", "height", "selected", "background-color"}


class _Fixture(DiagramFixture):
    tags = DiagramFixture.tags | {"marquee"}


def source(path, grid):
    name = path.relative_to(grid).as_posix()
    if sha256(path.read_bytes()).hexdigest() != HASHES.get(name):
        raise ValueError("unreviewed positioned script or marquee")
    f = _Fixture(path, grid)
    if f.special or f.stack or f.loose_text or len(f.scripts) != int(name not in (DIRECT, NESTED)):
        raise ValueError("unexpected positioning script")
    if name == INSERT:
        # Cascade the final node, insert its native box only after the
        # first forced layout of the anonymous sibling.
        f.nodes[1]["style_changes"] = [["display", "block"]]
    return dict(selector="*", nodes=f.nodes, css=stylesheet(f.css), check_wrapper=True, images={})


def _insert(nodes, styles, ref, css):
    if (len(nodes) != 2 or len(ref) != 2 or any(n["tag"] != "div" for n in nodes+ref)
            or styles[1].get("position") != "absolute" or nodes[1]["parent"] != 0
            or any(s.get("color") != "rgba(0, 0, 0, 0)" for s in styles)
            or any(n["parent"] != -1 or n["text"].strip(reference.SPACE) for n in ref)):
        raise ValueError("unknown anonymous sibling")
    root, leaf = styles
    if not all(reference.length(leaf.get(k, "0px")) > 0 for k in ("width", "height")):
        raise ValueError("transparent text can affect automatic absolute sizing")
    # The text is fully transparent. The anonymous label still participates
    # in native track sizing. The definite absolute box paints its background.
    anonymous = glyph_paint.label(nodes[0]["text"], root) | dict(visibility_hidden=True)
    tree = [dict(nodes[0], text=""), dict(nodes[1], text="")]
    row = diagram.request(tree, styles, 0)
    row["children"].insert(0, anonymous)
    return row | dict(property="abspos-insert", expected_rectangles=reference.rectangles(ref, css))


def _fixed(style):
    return [reference.length(style[k]) for k in ("width", "height")]


def _changes(nodes, styles, ref, css, swap):
    if (len(nodes) != (6 if swap else 3) or len(ref) != (5 if swap else 1)
            or [n["parent"] for n in ref] != ([-1, 0, -1, 2, 3] if swap else [-1])
            or any(n["tag"] != "div" for n in nodes+ref)):
        raise ValueError("invalid positioned wrapper")
    for i in range(2 if swap else 1):
        k = i*3
        outer, root, child = styles[k:k+3]
        if ([n["parent"] for n in nodes[k:k+3]] != [-1, k, k+1] or outer.get("position") != "relative"
                or outer.keys() - BLOCK - {"position", "margin-bottom"} or not BLOCK <= outer.keys()
                or child.get("position") != ("absolute" if swap else None)
                or root.get("position") != ("relative" if swap and i == 0 else None)):
            raise ValueError("different initial positioning state")
        w, h = _fixed(outer)
        context = dict(cb_x=0, cb_y=0, cb_width=w, cb_height=h) if swap and i == 1 else None
        row = diagram.request([dict(nodes[k+1], parent=-1), dict(nodes[k+2], parent=0)],
                              [root, child], 0, context, parent=outer)
        row["context"].update(host_width=w, host_height=h)
        target = css[2*i:2*i+(2+i if swap else 1)]
        if (any(s.keys() - BLOCK - {"margin-bottom"} or not BLOCK <= s.keys() for s in target) or
                target[0].get("margin-bottom") != outer.get("margin-bottom")):
            raise ValueError("unexpected positioned reference")
        layers = []
        u, v = _fixed(target[0])
        if (u, v) != (w, h):
            raise ValueError("different positioned frame dimensions")
        for style in target:
            if "margin-bottom" in style and style is not target[0]:
                raise ValueError("unexpected inner margin")
            if style["width"].endswith("%") and style["height"].endswith("%"):
                u *= float(style["width"][:-1])/100
                v *= float(style["height"][:-1])/100
            else:
                u, v = _fixed(style)
            layers += reference.frame(style, 0, 0, u, v, [0]*4)
        yield row | dict(property="abspos-change", panel_index=i, backdrop=reference.frame(outer, 0, 0, w, h, [0]*4),
                         held_tile=i, expected_rectangles=layers)


def _contained(nodes, styles, ref, css, path):
    nested = path == NESTED
    if ([n["parent"] for n in nodes] != ([-1, 0, 1, 2] if nested else [-1, 0, 1])
            or [n["parent"] for n in ref] != ([-1, 0, 0, 2] if nested else [-1, 0, 1])
            or any(n["tag"] != "div" for n in nodes[:-1]+ref) or nodes[-1]["tag"] != "marquee"
            or styles[-2].get("position") != "absolute"):
        raise ValueError("unexpected strict positioning host")
    target = diagram.request(ref, css, 0)
    style = dict(styles[-2])
    mode = style.pop("contain", None)
    if (mode != (None if path == CONTAIN else "strict") or
            styles[-1].keys() != BLOCK | {"display", "overflow-x", "overflow-y", "white-space"} or
            styles[-1]["display"] != "inline-block" or styles[-1]["white-space"] != "nowrap"
            or any(styles[-1]["overflow-"+d] != "hidden" for d in "xy")):
        raise ValueError("unexpected marquee metrics")
    # Empty marquee has no moving text. An anonymous single-cell grid
    # preserves its definite percentage basis, origin and strict containment.
    row = diagram.request(nodes[:-1], [*styles[:-2], style], 0)
    host = row["children"][0]
    if nested:
        host = host["children"][0]
    leaf = boxes.dimensions(styles[-1])
    diagram.decorate(nodes[-1], {k: v for k, v in styles[-1].items() if k in BLOCK}, leaf, False)
    host.update(template="display:grid" + (";contain:strict" if mode else ""), children=[leaf])
    if path == CONTAIN:
        row.update(property="abspos-contain", to="display:grid;contain:strict")
    if protocol.request(0, row) == protocol.request(0, target):
        raise ValueError("identical contained positioning requests")
    return row | dict(reference_case=target)


def requests(nodes, styles, ref, css, name, path):
    if path == INSERT:
        rows = [_insert(nodes, styles, ref, css)]
    elif any(n["text"].strip(reference.SPACE) for n in nodes+ref):
        raise ValueError("unexpected positioning text")
    elif path in (SWAP, CHANGE):
        rows = _changes(nodes, styles, ref, css, path == SWAP)
    else:
        rows = [_contained(nodes, styles, ref, css, path)]
    return [row | dict(reference=name) for row in rows]
