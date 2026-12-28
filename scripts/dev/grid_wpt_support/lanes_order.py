"""Order-modified lane placement against independent, intrinsic flex stacks."""
from hashlib import sha256

from . import boxes, diagram
from .reftest_header import DiagramFixture, stylesheet

NAME = "grid-lanes/order/grid-lanes-order-001.html"
PINS = {
    NAME: "f4540a1bc3dd173654cdf5ca0f77adcad6e4f98f81d44d9830e48f8a4deab547",
    NAME.replace(".html", "-ref.html"): "0800237f6dc8df05ecf4eecf1a05b68aed29ec1d5fbf7d197692db01397bcc77",
}


class Order(DiagramFixture):
    tags = DiagramFixture.tags | {"flex"}


def source(path, grid):
    # The flex equivalence below is for these nonshrinking stacks only.
    if sha256(path.read_bytes()).hexdigest() != PINS.get(path.relative_to(grid).as_posix()):
        raise ValueError("unreviewed order stacks")
    f = Order(path, grid)
    if f.stack or f.special or f.executable or f.loose_text or any(f.document_attrs.values()):
        raise ValueError("unexpected order document")
    return dict(nodes=f.nodes, css=stylesheet(f.css), check_wrapper=True, selector="*", images={})


def _frame(nodes, styles, lane):
    css = [dict(s) for s in styles]
    flex = [i for i, n in enumerate(nodes) if n["tag"] == "flex"]
    if (css[0].get("display") != ("inline-grid-lanes" if lane else "inline-grid") or
            len(flex) != (0 if lane else 2) or
            sorted(n["text"].strip() for n in nodes if n["tag"] == "item") != list("123456")):
        raise ValueError("unexpected order grid")
    # Borrow the ordinary diagram box builder, not its root template.
    css[0]["display"] = "inline-grid"
    for i in flex:
        s = css[i]
        if (nodes[i]["parent"] != 0 or sum(n["parent"] == i for n in nodes) != 2 or
                s.get("display") != "flex" or s.get("height") != "fit-content" or
                s.pop("flex-direction", "") != "column"):
            raise ValueError("expected intrinsic vertical stacks")
        # With no flexible growth or shrinkage these are one-track
        # columns of intrinsic rows. Keep gap, width calc and offsets.
        s.update({"display": "grid", "grid-auto-rows": "max-content"})
    row = diagram.request(nodes, css, 0, flush=True)
    if lane:
        row["context"].update(grid_profile=1, lane_tree=True)
    row.update(declarations=boxes.template(styles[0]), property="lane-frame", order_labels=True,
               alignment_frame=True, exact_label_frame=True)
    return row


def requests(test, styles, ref, ref_styles, name, flush):
    if flush is not True:
        raise ValueError("unexpected order margins")
    row = _frame(test, styles, True)
    return [row | dict(reference=name, reference_case=_frame(ref, ref_styles, False))]
