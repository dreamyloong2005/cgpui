"""Serialize one CSS tree; no comparison or fixture information is accepted."""
import math


def _number(value):
    if not isinstance(value, (float, int)) or not math.isfinite(value):
        raise ValueError(f"invalid box field {value!r}")
    return str(int(value)) if isinstance(value, bool) else str(value)


def _tree(node):
    fields = dict(node)
    declarations = fields.pop("style", "")
    children = fields.pop("children", [])
    yield declarations.encode().hex() or "-"
    yield str(len(fields))
    yield str(len(children))
    for key, value in sorted(fields.items()):
        if not key.isidentifier():
            raise ValueError(f"bad box key {key!r}")
        if key.startswith("margin_") and value == "auto":
            key, value = "auto_" + key, 1
        yield key
        yield _number(value)
    for child in children:
        yield from _tree(child)


def request(box):
    root = dict(box)
    constraints = [_number(root.pop("available_" + axis, -1)) for axis in ("width", "height")]
    return "layout " + " ".join([*constraints, *_tree(root)])
