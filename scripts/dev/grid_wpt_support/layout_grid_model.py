"""Independent size-only probes for fixed tracks on a button or viewport grid."""
from hashlib import sha256
import re

from . import boxes, cascade
from .fixtures import Fixture
from .measurements import Layout, metrics

BUTTON = "grid-model/grid-button-001.html"
SHRINK = "grid-model/grid-size-shrink-to-fit-001.html"
DIGESTS = {
    BUTTON: "ebc62ea75b5735dcfd35c7eb6a4fdedbb16d2fc19c14d46cdf6b4ac2c371d954",
    SHRINK: "947756a8b644d64c6ccdb1cc71a08301619367dfe621e98c2cecd270221bef19",
}


class ButtonDocument(Fixture):
    """Use the original button in the cascade, not a block style approximation."""
    def handle_starttag(self, tag, attrs):
        if tag == "button":
            super().handle_starttag("div", attrs)
            self.nodes[-1]["tag"] = tag
        else:
            super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "button":
            if not self.stack or self.nodes[self.stack[-1]]["tag"] != tag:
                raise ValueError("unbalanced button")
            self.stack.pop()
        else:
            super().handle_endtag(tag)


def label(text, style):
    if not re.fullmatch(r"[A-Za-z0-9 ]{1,48}", text):
        raise ValueError("unsupported fixed-track label")
    em = boxes.px(style.get("font-size", "16px"))
    return dict(text_em=em, **{f"text_char_{i}": ord(ch) for i, ch in enumerate(text)})


class Button(Layout):
    def item(self, n, indices):
        node, style = self.nodes[n], self.styles[n]
        if (node["tag"] != "span" or self.children[n] or node["parent"] != 0
                or metrics(node).keys() != {"data-expected-width"} or not style.get("selected")
                or style.get("box-sizing") != "border-box" or "width" in style):
            raise ValueError("unsupported button child")
        indices.append(n)
        # The only observations are stretched border-box widths. Keep
        # the text and let Grid allocate the native label on fixed tracks.
        return boxes.dimensions(style) | label(node["text"].strip(), style)


def _button(nodes, styles):
    root = styles[0]
    if (nodes[0]["tag"] != "button" or root.get("display") != "grid" or len(nodes) != 3
            or nodes[0]["text"].strip() or root.get("box-sizing") != "border-box"
            or not re.fullmatch(r"\d+px \d+px", root.get("grid-template-columns", ""))):
        raise ValueError("expected a two-track Grid button")
    # HTML button's default auto width is shrink-to-fit.
    return Button(nodes, [dict(root, display="inline-grid"), *styles[1:]])


def _viewport(nodes, styles):
    # These two out-of-flow grids use the initial containing block, not
    # the static wrapper. With auto insets, their shrink-to-fit width is
    # computed identically; the script never queries position.
    result = styles.copy()
    for i, style in enumerate(styles):
        if style.get("position") not in ("fixed", "absolute"):
            continue
        p = nodes[i]["parent"]
        if (p < 0 or nodes[p]["parent"] != -1 or styles[p].keys() != {"width", "height"}
                or style.keys() - {"display", "position", "grid-template-columns", "grid-template-rows", "selected"}
                or style.get("display") != "grid" or not style.get("selected")
                or metrics(nodes[i]).keys() != {"data-expected-width", "data-expected-height"}
                or not re.fullmatch(r"\d+px(?: \d+px)*", style.get("grid-template-columns", ""))):
            raise ValueError("unsupported viewport sizing grid")
        result[p] = {"width": "800px", "height": "600px"}
        result[i] = dict(style, position="absolute")
    return Layout(nodes, result)


def cases(grid, name, browser):
    path = grid / name
    if sha256(path.read_bytes()).hexdigest() != DIGESTS.get(name):
        raise ValueError("unreviewed Grid sizing fixture")
    if name == BUTTON:
        fixture = ButtonDocument(path, grid)
        code, = fixture.scripts
        selector, = re.findall(r'checkLayout\("(\[data-expected-width\])"\)', code)
    else:
        fixture = Fixture(path, grid)
        (selector, _), = fixture.stages()
    data = dict(nodes=fixture.nodes, css="\n".join(fixture.css), selector=selector)
    styles, = cascade.computed_styles([data], browser)
    host = _button if name == BUTTON else _viewport
    return list(host(fixture.nodes, styles).cases())
