"""Check fr rows after switching the same grid between auto and definite height."""
from hashlib import sha256

from . import cascade, layout_hosts
from .fixtures import Fixture

NAME = "layout-algorithm/grid-flex-rows-container-height-change-001.html"
DIGEST = "12327e831fa9b7c4ae88bdfa62dddafae5afe567e30d32c441828bee1b0230fd"


class HeightDocument(Fixture):
    def handle_starttag(self, tag, attrs):
        if tag == "hr" and not self.stack:
            # Only separates the independent blocks. This fixture measures
            # dimensions, never body-relative positions.
            return
        super().handle_starttag(tag, attrs)


def transition(first, last):
    if (first["kind"] != "geometry" or last["kind"] != "geometry" or
            first["children"] != last["children"] or first["declarations"] != last["declarations"]
            or first["checks"] != last["checks"] or not last["checks"]
            or any(c["key"] not in ("width", "height") for c in last["checks"])):
        raise ValueError("unexpected changing flexible row context")
    before, after = first["context"].copy(), last["context"].copy()
    a, b = before.pop("height", None), after.pop("height", None)
    if (before != after or set(after) != {"width"} or (a is None) == (b is None)
            or (a if b is None else b) <= 0):
        raise ValueError("expected auto and definite height in a fixed-width block")
    # Each target is an independent block. A positive content height is an
    # exact root allocation; auto gets an unconstrained block axis instead.
    heights = "\x1e".join("auto" if h is None else str(h) for h in (a, b))
    return dict(last, property="height-swap", context=after, phases=2, to=heights)


def cases(grid, browser):
    path = grid / NAME
    if sha256(path.read_bytes()).hexdigest() != DIGEST:
        raise ValueError("unreviewed flexible row document")
    fixture = HeightDocument(path, grid)
    (selector, updated), = fixture.stages()
    trees = (fixture.nodes, updated)
    inputs = [dict(selector=selector, css="\n".join(fixture.css), nodes=nodes) for nodes in trees]
    styles = cascade.computed_styles(inputs, browser)
    before, after = (list(layout_hosts.cases(nodes, computed))
                     for nodes, computed in zip(trees, styles, strict=True))
    if len(after) != sum("style_changes" in n for n in updated) or not after:
        raise ValueError("missing flexible row transition")
    return [transition(a, b) for a, b in zip(before, after, strict=True)]
