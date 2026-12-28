"""Replay the exact, reviewed ordinary Grid reflow and positioning triggers.

Digests bind every style and operation. No script, selector engine, computed
browser geometry or pre-clamped track value is used by the crash host.
"""
from hashlib import sha256
import re

from . import boxes
from .parsing_cases import case
from .parsing_fixtures import Fixture

SHRINK = "grid-definition/grid-auto-fit-out-of-flow-shrink-crash.html"
REPLACE = "grid-stale-layoutbox-crash.html"
LIMIT = "grid-formatting-context-fallback-crash.html"
FLUSH = "grid-definition/grid-minimum-contribution-fixed-size-crash.html"
APPEND = "grid-definition/grid-add-item-with-positioned-items-crash.html"
POSITION = "abspos/positioned-grid-items-crash.html"
INLINE = "chrome-521184744-crash.html"
ORDER = "firefox-bug-1958131-crash.html"
FLEX = "abspos/abspos-in-flexbox-in-grid-crash.html"
DIGESTS = {
    FLEX: "980b2c09ee472499a5e34074decb77d67c71619bbc52f6c3aa7b91779ab00bb4",
    ORDER: "510046b62c9d84242ecba914da27852c1fce6a97cf04f3023a70b0ce8c8083c9",
    SHRINK: "81bb8ccc70dd273691eb1ec54e1502a6da0017fc5fddbac2c0c2192a9e5ec068",
    REPLACE: "6ca8d2f0904d92a0a519dd957e096e2ccd61d155d89f780fc5c41a3a710f4238",
    LIMIT: "c5434f062884412ced3dd14d1550d75d9f61fa4131cc157f73c1a85cc202487d",
    FLUSH: "239d047bc999456bc036ac18015efbae93d1fc206e4cd9082069b571629a22ad",
    APPEND: "bbea308e624683f5888ae7a51979228dda80a3f1e33d1e571d7cc30688cc408e",
    POSITION: "92e0a5b1a6ef99358e1853caa25c45fec94d22d45687228ece668719297c9722",
    INLINE: "ca0d6eedb32e9a20755f03ea5cc10d0e1c05c0aaccd637edfe2bf7b08fe2157c",
}
GRID_SHEET = "b2f35862e7b8fa9dcae8f4f8d25add78d93f3e7993e08a4337030a4dd2d4425e"
PLACEMENT = {"grid-column", "grid-row", "aspect-ratio", "max-width", "order"}


def box(style):
    if style.get("position") in ("absolute", "fixed"):
        return dict(absolute=True, viewport_cb=True, fixed=style["position"] == "fixed")
    return dict(boxes.dimensions(style), declarations=boxes.declarations(style, PLACEMENT))


def request(path, name):
    if sha256(path.read_bytes()).hexdigest() != DIGESTS[name]:
        raise ValueError("unreviewed Grid crash program")
    if name == POSITION and sha256((path.parents[2] / "support/grid.css").read_bytes()).hexdigest() != GRID_SHEET:
        raise ValueError("unreviewed positioned Grid stylesheet")
    document = Fixture(path)
    if name == ORDER:
        # The body itself is the grid. Preserve the exact signed decimal
        # integer through transport so only the native parser clamps it.
        body = re.search(r'<body style="([^"]+)">', path.read_text(encoding="utf-8"))[1]
        return case(1, "crash", body, "", "no crash", context=dict(available_width=784),
                    children=[box(document.style(e)) for e in document.stack[0].children])
    root, = document.stack[0].children
    if name == FLEX:
        grid, = root.children
        block, = grid.children
        flex, = block.children
        leaf, = flex.children
        if ([document.style(n) for n in (root, grid, block, flex, leaf)] !=
                [dict(display="flex", position="relative"), dict(display="grid"), {},
                 dict(display="flex"), dict(position="absolute")]):
            raise ValueError("unexpected flex Grid positioning context")
        inner = dict(flex_host=True, children=[boxes.dimensions(document.style(leaf))])
        return case(1, "crash", boxes.template(document.style(grid)), "nested-flex", "no crash",
                    context=dict(boxes.root_box({"display": "block"}, {}), relative_flex=True),
                    children=[dict(block_anchor=True, children=[inner])],
                    adaptation="relative flex > Grid > block > flex > absolute")
    wrapper = {}
    if name == SHRINK:
        wrapper = document.style(root)
        root, = root.children
    style = document.style(root)
    context = boxes.root_box(style, wrapper)
    children = [box(document.style(e)) for e in root.children]
    context["initial_count"] = len(children)
    update, operation = "", "flush"
    if name == SHRINK:
        operation = "resize"
        context["available_width"] = context.pop("width")
        _, js = document.scripts[0]
        context["next_width"] = boxes.px(re.search(r'container.style.width = "([^"]+)";', js)[1])
        node, = root.children[0].children
        absolute = document.style(node)
        if absolute.get("position") != "absolute" or absolute.get("inset") != "0":
            raise ValueError("expected a grid-positioned descendant")
        descendant = dict(absolute=True, declarations=boxes.declarations(absolute, PLACEMENT),
                          left=0, right=0, top=0, bottom=0)
        children[0].update(block_anchor=True, children=[descendant])
    elif name == REPLACE:
        operation = "replace-last"
        children.append(box(document.rules[".item2"]))
    elif name == LIMIT:
        operation = "placement"
        update = boxes.declarations(document.rules[".item.max"], PLACEMENT)
    elif name == APPEND:
        operation = "append"
        children.extend([{}, box(document.rules[".absolute"])])
    elif name == INLINE:
        # Two adjacent inline-blocks: no separating break-space width.
        atom = document.rules["span"]
        w = boxes.px(atom["width"])
        context["available_width"] = 784
        children[1].update(min_content=w, max_content=2*w, word_0=w, word_1=w,
                           line_height=boxes.px(atom["height"]))
    return case(1, "crash", boxes.template(style), "grid-reflow", "no crash", context=context,
                children=children, to=update, underlying=operation, adaptation="native " + operation)
