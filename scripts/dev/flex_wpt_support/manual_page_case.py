"""Build the same source in screen and paged media; never supply expected page cuts."""
from . import manual_page_source, protocol
from .geometry_text import text_fields
from .position_style import dimensions
from .reference_css import COLORS

# US Letter landscape print area at 96 CSS px/in with 1in / 1.25in margins.
WIDTH, HEIGHT = 864, 576


def _hex(text):
    return text.encode("ascii").hex() or "-"


def collect(path, row, face, em, paged):
    head, nodes, tail, rules = manual_page_source.markup(path)
    boxes, meta = [], []
    for i, (node, style) in enumerate(zip(nodes, manual_page_source.styles(nodes, rules[:1+int(paged)], em),
                                          strict=True)):
        if i == 0 and style.get("display") != "flex":
            raise ValueError("expected a flex root")
        breaks = ";".join(f"{k}:{style.pop(k)}" for k in list(style) if k.startswith("break-"))
        background = COLORS[style.pop("background")] if "background" in style else -1
        box, paint = dimensions(style, child=bool(i))
        if node["tag"] == "p" and node["text"]:
            # An indefinite column resolves flex:1's 0% basis from line
            # content; a paragraph with a marker is not an empty block.
            box.update(text_fields(dict(text=node["text"], default_family=face), {"font-size": f"{em}px"}))
        colors = {border[2] for border in paint["borders"].values()}
        if len(colors) > 1:
            raise ValueError("unexpected paged border")
        meta.append([background, next(iter(colors), -1), _hex(breaks), _hex(node["text"])])
        boxes.append(box)
    box = dict(boxes[0], children=boxes[1:], available_width=WIDTH, available_height=HEIGHT)
    return dict(box=box, meta=meta, media="print" if paged else "screen",
                heading=head, trailing=tail, family=face, em=em, sheet=[WIDTH, HEIGHT])


def request(case):
    fields = [case["media"], *case["sheet"], case["em"], _hex(case["family"]),
              _hex(case["heading"]), _hex(case["trailing"])]
    fields.append(protocol.request(case["box"]).removeprefix("layout "))
    fields.extend(v for row in case["meta"] for v in row)
    return "manual page " + " ".join(map(str, fields))
