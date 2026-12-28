"""Root html as a flex container, with an explicit or implicit body."""
import re

from .position_source import declarations
from .reference_labels import label


def _tree(doc, browser, *, control):
    attr = doc.document_attrs["html"]
    if doc.document_attrs.get("body") or attr.keys() != {"style"} or doc.ahem:
        raise ValueError("styled body or unsupported root")
    style = dict(declarations(attr["style"]))
    pattern = r"\s*(div|html)\s*\{([^{}]+)\}\s*"
    sheet = re.fullmatch(pattern, doc.css[0])
    if not sheet or sheet[1] != ("div" if control else "html"):
        raise ValueError("expected a single container style")
    nested = dict(declarations(sheet[2]))
    for rule in (style, nested):
        if rule.keys() != {"display", "justify-content"} or rule["display"] != "flex":
            raise ValueError("expected horizontal document flex")
    body = dict.fromkeys(("margin_top", "margin_right", "margin_bottom", "margin_left"), 8)
    if control:
        node, = doc.nodes
        if doc.content or node["tag"] != "div" or node["attrs"]:
            raise ValueError("unexpected control body")
        text = node["text"].strip()
        run = dict(label(text, {}, browser), text_anonymous=True)
        div = dict(flex=True, style=sheet[2].strip(), children=[run])
        body.update(children=[div])
    else:
        text, = doc.content
        if doc.nodes:
            raise ValueError("unexpected body child")
        # The margin belongs to the body block, not to its inline text.
        body.update(children=[label(text, {}, browser)])
    if not re.fullmatch("[A-Za-z]+", text):
        raise ValueError("not a single unbroken label")
    # The root selector only duplicates the inline declarations. Inline
    # style wins, and both explicit and implied body use the UA margins.
    root = dict(flex=True, style=attr["style"], children=[body], available_width=800)
    return root, text


def build(test, target, browser):
    root, text = _tree(test, browser, control=False)
    other, label_text = _tree(target, browser, control=True)
    if text != label_text:
        raise ValueError("different document text")
    return dict(boxes=[root, other], text=text, implied_body="body" not in test.document_attrs,
                surface=dict(document_item="root"))


def compare(case, results):
    (root, _, text), (control, _, _, run) = results
    if min(text[2:] + run[2:]) <= 0 or root[2] != 800 or control[2] != 800:
        raise ValueError("empty document or wrong viewport")
    same = all(abs(a-b) <= 1/64 for a, b in zip(text, run, strict=True))
    return dict(status="passed" if same else "failed", actual=text, reference_label=run, bounds=results)
