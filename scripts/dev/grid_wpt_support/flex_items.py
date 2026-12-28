"""Read fixed flex line *inputs*. Only the native adapter resolves the lines.

Each flex item contains one atomic inline box and a zero-height strut. This
can contribute a baseline to the Grid, not a descendant geometry or paint test.
"""
from .boxes import px

COMMON = {"writing-mode", "font-size", "line-height", "selected"}
OUTER = COMMON | {"display", "column-gap", "row-gap", "flex-direction", "flex-wrap",
                  "align-self", "justify-self", "order"}
ATOMIC = COMMON | {"display", "width", "height", "outline-style"}
GROUPS = {"stretch": 0, "baseline": 1, "last baseline": 2}


def _empty_block(n, nodes, styles, children):
    # A single empty block contributes its fixed height and no inline
    # content to a horizontal nowrap line. The grid (not this adapter)
    # resolves the flex container's percentage against its grid area.
    # An explicit zero minimum constrains only the outer grid item. Keep
    # the value in boxes.dimensions() and do not change the line metrics.
    if (styles[n].keys() - {"display", "height", "min-height", "selected"} or
            styles[n].get("min-height", "0px") != "0px" or len(children[n]) != 1):
        return None
    item, = children[n]
    if styles[item] or nodes[item]["text"].strip() or len(children[item]) != 1:
        return None
    leaf, = children[item]
    if (styles[leaf].keys() != {"height"} or nodes[leaf]["text"].strip() or
            children.get(leaf) or nodes[item]["tag"] != "div" or nodes[leaf]["tag"] != "div"):
        return None
    return dict(flex_count=1, inline_0=0, block_0=px(styles[leaf]["height"]),
                before_0=0, after_0=0, group_0=0)


def content(n, nodes, styles, children):
    style = styles[n]
    mode = style.get("writing-mode")
    if (mode not in (None, "vertical-rl", "vertical-lr") or
            mode != styles[nodes[n]["parent"]].get("writing-mode") or
            nodes[n]["text"].strip() or not 0 < len(children[n]) <= 16):
        raise ValueError("unsupported flex container content")
    if block := _empty_block(n, nodes, styles, children):
        return block
    inline, block = ("height", "width") if mode else ("width", "height")
    start, end = {None: ("top", "bottom"), "vertical-rl": ("right", "left"),
                  "vertical-lr": ("left", "right")}[mode]
    direction = style.get("flex-direction", "row")
    column = direction.startswith("column")
    main = block if column else inline
    wrap = style.get("flex-wrap", "nowrap")
    if any(not k.startswith(("padding-", "border-")) for k in style.keys() - OUTER - {main}):
        raise ValueError("unsupported flex container style")
    # Intrinsic measurements are static only for nowrap auto sizes or
    # multi-line containers whose wrapping limit is a definite length.
    if ((wrap != "nowrap") != (main in style) or
            (main in style and px(style[main]) <= 0)):
        raise ValueError("flex main size requires dynamic line resolution")
    row_gap = px(style.get("row-gap", "0px"))
    column_gap = px(style.get("column-gap", "0px"))
    result = dict(flex_count=len(children[n]), column=column, vertical=bool(mode),
                  vertical_rl=mode == "vertical-rl", reverse_main=direction.endswith("-reverse"),
                  reverse_lines=wrap == "wrap-reverse", main_gap=row_gap if column else column_gap,
                  cross_gap=column_gap if column else row_gap)
    fields = COMMON if column else COMMON | {"margin-" + start, "margin-" + end, "align-self"}
    for index, item in enumerate(children[n]):
        s = styles[item]
        if (s.keys() - fields or s.get("writing-mode") != mode or s.get("line-height") != "0px"
                or nodes[item]["text"].strip() or len(children[item]) != 1):
            raise ValueError("unsupported flex item")
        leaf, = children[item]
        child = styles[leaf]
        group = GROUPS.get(s.get("align-self", "stretch"))
        if (child.keys() - ATOMIC or child.get("display") != "inline-block"
                or child.get("writing-mode") != mode or nodes[leaf]["text"].strip()
                or "image" in nodes[leaf] or children.get(leaf) or group is None):
            raise ValueError("unsupported flex inline content")
        for key, value in (("inline", child.get(inline, "")), ("block", child.get(block, "")),
                           ("before", s.get("margin-" + start, "0px")),
                           ("after", s.get("margin-" + end, "0px"))):
            length = px(value)
            if length < 0:
                raise ValueError("negative flex item edge")
            result[f"{key}_{index}"] = length
        result[f"group_{index}"] = group
    return result
