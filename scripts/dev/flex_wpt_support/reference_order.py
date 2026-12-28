"""Order plus reverse flow, checked against stacked or right-floated paragraphs."""
import re

from .flows_source import cascade
from .position_style import dimensions
from .reference_blocks import BODY_WIDTH
from .reference_labels import defaults, label
from .reference_visual_source import Visual, item
from .row_ink_source import describe

TARGET = re.compile(r"order-with-(?:row|column)-reverse\.html")


def _read(path, url, em):
    doc = Visual(path, url)
    if doc.scripts or doc.headings or not doc.caption or doc.link:
        raise ValueError("unexpected order diagram")
    cascade(doc, em)
    host, = doc.roots
    if any(c["tag"] != "p" or c["children"] or c.get("underline") for c in host["children"]):
        raise ValueError("expected single-word paragraphs")
    return doc.refs, doc.caption, host


def _plan(control, labels, probes, browser):
    if control["style"]:
        raise ValueError("unexpected reference wrapper style")
    texts, items = [], []
    for node in control["children"]:
        t = dict(node["style"])
        if t == {"margin": "0"}:
            t.update(display="block", width="100%")
        elif t.keys() != {"float", "margin-top", "margin-bottom"} or t["float"] != "right":
            raise ValueError("unexpected order control")
        texts.append(node["text"])
        items.append(dict(t, probe=len(probes)))
        probes.append(dict(measure_text=True, **label(node["text"], t, browser)))
    if not texts or len(set(texts)) != len(texts) or sorted(texts) != sorted(labels):
        raise ValueError("mismatched order labels")
    # The unpainted float wrapper is normalized to the occupied strip.
    return dict(style={"width": f"{BODY_WIDTH}px"}, items=items, order=[texts.index(t) for t in labels])


def collect(path, row, ref, browser):
    url, = row["urls"]
    prefix = "/css/css-flexbox/order/"
    if (url != prefix + path.name or ref != prefix + path.stem + "-ref.html"
            or any(v["metadata"] for v in row["variants"])):
        return []
    try:
        face, em = defaults(browser)
        references, caption, test = _read(path, url, em)
        chain, other, control = _read(path.with_name(ref[len(prefix):]), ref, em)
        if references != row["references"] or caption != other or chain or test["style"]["display"] != "flex":
            return []
        box, _ = dimensions(test["style"])
        children, labels, probes = [], [], []
        for node in test["children"]:
            native, desc = item(node, face, em, probes)
            children.append(native)
            labels.append(desc["label"])
        plan = _plan(control, labels, probes, browser)
        box.update(available_width=BODY_WIDTH, children=children)
        source, other = describe(test, True), describe(control, True)
        if not source or not other:
            raise ValueError("unsupported paragraph paint")
        other["items"] = [other["items"][i] for i in plan["order"]]
        return [dict(kind="reftest", name="order/" + path.name, reference=ref, identities=[labels],
                     surface=dict(labels=[source]), row_controls=[other],
                     comparison="intrinsic-label-border-boxes", boxes=[box, *probes], expected=[plan])]
    except (ValueError, TypeError, KeyError):
        return []
