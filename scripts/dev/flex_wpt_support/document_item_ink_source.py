"""Transport only each authored tree and its own document colors."""
from copy import deepcopy


def _ink(node):
    if node.get("flex") or node.get("text_label") or node.get("editor_em"):
        node["run_ink"] = 0
    yield node
    for child in node.get("children", []):
        yield from _ink(child)


def requests(case, request):
    surface = case["surface"]
    kind = surface["document_item"]
    if len(case["boxes"]) != (1 if kind == "iframe" else 2):
        raise ValueError("incorrect document tree count")
    queries = []
    for index, box in enumerate(case["boxes"]):
        root = deepcopy(box)
        nodes = list(_ink(root))
        mode, fields = kind, []
        if kind == "iframe":
            for frame, rgb in zip(root["children"], case["colors"], strict=True):
                if not frame.get("svg_no_ratio") or not frame.get("clip_overflow"):
                    raise ValueError("unsupported frame content or aspect ratio")
                frame.update(image_background=rgb)
        elif kind == "editor":
            # The box protocol uses this field for a style background on
            # immutable image/editor controls. It does not add an image.
            nodes[-1]["image_background"], nodes[-1]["border_ink"] = surface["brushes"][index]
        elif kind == "button":
            fields = surface["brushes"][index]
        elif kind == "columns":
            if index:
                mode = "words"
            else:
                fields = case["colors"]
        elif kind == "quirks":
            if index:
                mode = "label"
            else:
                fields = case["origin"] + case["colors"]
        elif kind != "root":
            raise ValueError("unsupported document paint")
        tree = request(root).removeprefix("layout ")
        queries.append(" ".join(map(str, ("panel", "document_item", mode, tree, *fields))))
    return queries
