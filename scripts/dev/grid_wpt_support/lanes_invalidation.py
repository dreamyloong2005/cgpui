"""Reviewed lane mutations. Retain the initial declaration and DOM order."""
from hashlib import sha256
import re

from .reftest_edges import Document
from .reftest_header import stylesheet

INVALIDATE = "grid-lanes/invalidation/grid-lanes-"
DIRECTION = INVALIDATE + "direction-dynamic-change-001.tentative.html"
PACK = INVALIDATE + "pack-dynamic-change.tentative.html"
MOVE = INVALIDATE + "reorder-child-dynamic-change.html"
TOLERANCE = "grid-lanes/item-placement/fit-tolerance/fit-tolerance-dynamic-update.html"
DIGESTS = {
    DIRECTION: "b3e9075e3b968fe93337897d60cadf924bfafee2736cdcea41bd5e201c6f596a",
    PACK: "aa613e48ad70982c90ff56fb164096ba7df951c695410e206c93b5c2439ab60d",
    MOVE: "f5871e02e30a8802704ce27830329f1567c34ff25cfa9f760a2db878acc7cf2a",
    TOLERANCE: "2140e4ac6aa9376ee477a4276cde9f16ebbd6ec922c5008bbc6245bd9a17a5ad",
}


def source(path, grid):
    name = path.relative_to(grid).as_posix()
    if sha256(path.read_bytes()).hexdigest() != DIGESTS[name]:
        raise ValueError("unreviewed lane mutation")
    doc = Document(path, grid)
    if doc.stack or doc.loose_text or doc.special or len(doc.scripts) != 1 or doc.scripts_seen != 1:
        raise ValueError("incomplete lane mutation")
    if name == MOVE:
        edit = "insert-before"
    else:
        key, keyword = re.search(r'\.style\.(gridLanesDirection|gridLanesPack|fitTolerance) = "(\w+)";',
                                 doc.scripts[0]).groups()
        edit = re.sub(r"[A-Z]", lambda m: "-"+m[0].lower(), key) + ":" + keyword
    return dict(selector="*", css=stylesheet(doc.css), nodes=doc.nodes, images=[], check_wrapper=True,
                lane_edit=edit)


def request(test, styles, ref, ref_styles, name, edit, flush, build):
    row = build(test, styles, ref, ref_styles, name, flush, lanes=True)
    if (row.get("property") or not row["children"] or row.get("backdrop") or
            any("template" in c or "children" in c or "absolute" in c or "image_width" in c
                for c in row["children"])):
        raise ValueError("expected one editable grid-lanes container")
    if edit == "insert-before":
        ids = [item["attrs"].get("id") for item in test if item["tag"] == "div"]
        if ids != ["gridLanes", None, "c", "b"] or len(row["children"]) != 3:
            raise ValueError("unexpected lane item order")
        row["context"].update(move_child=ids.index("b")-1, before_child=ids.index("c")-1)
    elif edit == "grid-lanes-direction:row" and "grid-lanes-direction:column" not in row["declarations"]:
        raise ValueError("lost initial lane orientation")
    row.update(property="lane-edit", to=edit)
    return row
