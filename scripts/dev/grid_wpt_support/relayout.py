"""Ordered, same-tree reflows. Only the reviewed mutation programs are accepted."""
from hashlib import sha256
import re

from .parsing_fixtures import Fixture, declarations
from .parsing_literals import Literals

MINIMUM = "grid-items/grid-item-dynamic-min-contribution-001.html"
REGROW = "layout-algorithm/grid-auto-row-regrows-after-container-height-shrinks-001.html"
WRAP = "layout-algorithm/grid-item-stale-block-size-001.html"
MUTATIONS = "grid-extrinsically-sized-mutations.html"
CHROME_CRASH = "chrome-crash-001.html"
TEXT_SHRINK = "grid-items/grid-item-min-block-size-dynamic-container-shrink-001.html"
TEXT_SUBGRIDS = "subgrid/sibling-nested-subgrids-overflow-hidden-contribution.html"
LANE_SUBGRIDS = "grid-lanes/subgrid/grid-subgridded-to-grid-lanes/" + TEXT_SUBGRIDS.split("/")[-1]
NESTED_QUERY = "subgrid/nested-grid-subgrid-resize.html"
INLINE_RESIZE = "firefox-bug-2084787.html"
DIGESTS = {
    NESTED_QUERY: "316ab95c5188f54640e7327cd28fc6d9d1e40fa80a1952d6a4051dd97092fb1d",
    INLINE_RESIZE: "a51d93abb897a2998f65306e04a99882e0f66dae925328496372b4ef9d1b5f61",
    TEXT_SHRINK: "e7ea6dfa36bfbd13375be68b88ca80e8f536010d19768e32f2d969fabf8c4fd7",
    TEXT_SUBGRIDS: "d289ac8868e116e4bfbf6aa81c61308b1f7867eb6d235df2be2312e88f6773d7",
    LANE_SUBGRIDS: "fd1eb35f5cc0e2730888ea713a5dde328c8d42da75bda3b79a9ac724b0e44521",
    MUTATIONS: "23d313bb16a4c6ef36021002e01547e6fc3d3e656dbd3d8b7ee685c3db338e2f",
    CHROME_CRASH: "b6c2805b474db1aa0ce6a8785d45b6bd034c7e069706d7330732e849ad6d51dd",
    MINIMUM: "7c99aa58388d733f74bf94e776526d981e28b0a9fe2ed4fabe384b233f56b636",
    REGROW: "14f0da55a4ec7f7e731c4692edbbcd1af4f0536d0f0c2fb5c934689fc1107f1a",
    WRAP: "d66cd3f1ccd76e07e209649bf843ac2f53c3ca85acdecf9713fa40d913a65ab5",
}


def cases(path, name):
    if sha256(path.read_bytes()).hexdigest() != DIGESTS[name]:
        raise ValueError("unreviewed Grid relayout fixture")
    if name in (MUTATIONS, CHROME_CRASH):
        from .relayout_mutations import crash, extrinsic
        return [crash(path) if name == CHROME_CRASH else extrinsic(path)]
    if name in (TEXT_SHRINK, TEXT_SUBGRIDS, LANE_SUBGRIDS):
        from .relayout_text import shrink, siblings
        return [shrink(path) if name == TEXT_SHRINK else siblings(path, lanes=name == LANE_SUBGRIDS)]
    if name in (NESTED_QUERY, INLINE_RESIZE):
        from .relayout_viewport import inline, query
        return [query(path) if name == NESTED_QUERY else inline(path)]
    source = Fixture(path)
    [(line, script)] = source.scripts
    line += script[:script.index("assert_equals")].count("\n")
    root = source.target("grid")
    context = source.context("grid")
    children = source.children("grid")
    expected, updates = [], []
    if name == MINIMUM:
        operation = "item-minimum"
        pairs = Literals(script[script.index("["):], line).value(0)
        for value, size in pairs:
            updates.append(f"min-height:{value};min-width:{value}")
            expected.extend([size, size])
    elif name == REGROW:
        operation = "height"
        updates = [str(context.pop("height")), *re.findall(r'grid.style.height = "(\d+)px"', script)]
        expected = re.findall(r"assert_equals\(item.offsetHeight, (\d+)", script)
        # An unstyled block containing only one fixed-height empty block.
        children[0].update(min_height=float(source.target("item")["min-height"]),
                           max_content=0, line_height=source.context("content")["height"])
    else:
        operation = "inline-size"
        widths = [root["width"], *re.findall(r'grid.style.width = "([\w-]+)"', script)]
        updates = ["inline-size:" + size for size in widths]
        expected = re.findall(r"assert_equals\(grid.offsetHeight, (\d+)", script)
    if len(updates) < 2 or len(expected) != len(updates) * (2 if name == MINIMUM else 1):
        raise ValueError("incomplete reflow sequence")
    return [dict(kind="relayout", property=operation, line=line, phases=len(updates),
                 declarations=declarations(root), context=context, children=children,
                 to="\x1e".join(updates), expected=[" ".join(expected)])]
