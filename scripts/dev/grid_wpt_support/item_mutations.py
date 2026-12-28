"""Anonymous items across a span removal or script-driven content replacement.

Keep text node boundaries and all collapsible spaces until CGPUI constructs
the anonymous items. The reference is a separate static Grid or block.
"""
from hashlib import sha256
import re

from .crash_mutations import GRID_SHEET
from .fixtures import Fixture
from .harness_sources import declarations
from .parsing_cases import case

MERGE = "grid-items/anonymous-grid-item-002.html"
SCRIPT = "grid-items/grid-item-script-001.html"
SVG = "grid-items/remove-svg-grid-item-001.html"
GRID_REF = "grid-items/anonymous-grid-items-002-ref.html"
BLOCK_REF = "reference/grid-item-script-001-ref.html"
ANON = "anonymous-grid-items-001.html"
REVEAL = "anonymous-grid-items-002.html"
SIMPLE = {ANON: "reference/anonymous-grid-items-001-ref.html", REVEAL: "anonymous-grid-items-002-ref.html"}
NAMES = {MERGE, SCRIPT, SVG, *SIMPLE}
_DIGEST = {
    ANON: "74eeedb00fc48ba9cb9fb3c160b90f9d236c37f2e30d65ba9df7f1fb66158c87",
    REVEAL: "5290bf106744f3e50ca14760fbb20c142b1463f3d4d2e626a7e6c5482e4f698d",
    SIMPLE[ANON]: "3b5813fa877279013aa232cf3d021baf178d1a215732e99355ebb04efdcb2e4b",
    SIMPLE[REVEAL]: "e725ca8dc685aabc9e260381aa11caade4205c0e31fb623d954295687d724c22",
    MERGE: "e054596981b8b6db573fa6bb0d0fe2e61d0e15cfdf74ffae98e85d58f60cf73d",
    GRID_REF: "d0d6bf1562c759afa6ca3139cebfd6274e4fad0b51758d2829181b21949bd714",
    SCRIPT: "924a4a6697f677907d11f50f2e18e5c6114e2ce8eb41a596b1303c05c8f3dbee",
    SVG: "5f84b57657694e46c4b3cb3bf94435c6ca263efba719b9c5984a41e5f9d6e922",
    BLOCK_REF: "96741cbf9e6de34ef62067a12aece0078bf0c85aba77e350ca0570c704ce46a5",
}


class _Document(Fixture):
    tags = {"p", "div", "span", "svg", "polygon", "hr"}

    def handle_endtag(self, tag):
        # In HTML the SVG end tag pops the still-open foreign polygon.
        if tag == "svg" and self.stack and self.nodes[self.stack[-1]]["tag"] == "polygon":
            super().handle_endtag("polygon")
        super().handle_endtag(tag)


def _read(grid, name):
    path = grid / name
    if sha256(path.read_bytes()).hexdigest() != _DIGEST.get(name):
        raise ValueError("unreviewed item mutation or reference")
    if name in (SCRIPT, SVG) and sha256((grid.parent / "support/grid.css").read_bytes()).hexdigest() != GRID_SHEET:
        raise ValueError("unreviewed Grid item sheet")
    doc = _Document(path, grid)
    if doc.stack or doc.loose_text or doc.special or doc.executable != (name in NAMES and name != ANON):
        raise ValueError("unexpected anonymous item document")
    return doc


def _text(value):
    if not re.fullmatch(r"[a-zA-Z .']{1,64}", value) or not value.strip():
        raise ValueError("unsupported anonymous Grid text")
    return dict(text_em=16, paint_label=True, **{f"text_char_{i}": ord(ch) for i, ch in enumerate(value)})


def _merge(doc, dynamic):
    caption, root, *other = doc.nodes
    if (caption["tag"] != "p" or root["tag"] != "div" or root["attrs"] != {"style": "display:grid"} or
            len(other) != int(dynamic) or doc.css):
        raise ValueError("expected one caption and one anonymous text grid")
    if dynamic:
        span, = other
        index, = root["offsets"]
        if span["tag"] != "span" or span["attrs"] != {"id": "remove"} or span["parent"] != 1 or span["text"]:
            raise ValueError("expected one removable empty span")
        children = [_text(root["text"][:index]), dict(remove_span=True), _text(root["text"][index:])]
    else:
        children = [_text(root["text"])]
    return case(root["line"], "reftest", root["attrs"]["style"], "item-text",
                underlying="merge" if dynamic else "grid", context=dict(width=784), children=children)


def _replace(doc, image):
    script, = doc.scripts
    text, = re.findall(r'grid.innerHTML = "([^"]+)"', script)
    root = doc.nodes[0]
    if root["text"].strip() or root["attrs"] != {"class": "grid"} or not doc.css:
        raise ValueError("expected a blank Grid before the replacement")
    rule = declarations(re.match(r"\.grid\s*\{([^}]+)}", doc.css[0])[1])
    if rule != {"display": "grid", "background-color": "grey"}:
        raise ValueError("unexpected Grid style")
    children = []
    if image:
        start, = root["offsets"]
        source = doc.path.read_text(encoding="utf-8")
        svg, = re.findall(r"<svg [^>]+>\s*<polygon [^>]+>\s*</svg>", source)
        height, = re.findall(r"height='(\d+)'", svg)
        # XML SVG image assets, unlike the original HTML, need a closed tag.
        children.append(dict(declarations=svg.replace("</svg>", "</polygon></svg>"),
                             svg_height=int(height), space_before=start))
    children.append(_text(text))
    return case(root["line"], "reftest", "display:" + rule["display"], "item-text", children=children,
                context=dict(width=784, fill_r=128, fill_g=128, fill_b=128),
                underlying="remove-svg" if image else "replace-script", to=root["text"])


def _anonymous(doc, plain, control):
    if plain:
        root = doc.nodes[1]
        raw = doc.nodes[-1]["text"]
        css = "" if control else root["attrs"]["style"]
        if control and doc.nodes[-1]["parent"] != 1 or not control and declarations(css) != {"display": "grid"}:
            raise ValueError("unexpected anonymous text root")
        return case(root["line"], "reftest", css, "item-text", context=dict(width=784),
                    underlying="block" if control else "raw", to=raw, children=[_text(raw.strip())])
    _, rule, root, span = doc.nodes
    css, target = root["attrs"]["style"], declarations(span["attrs"]["style"])
    if (rule["tag"] != "hr" or span["tag"] != "span" or span["parent"] != 2 or span["text"] or
            target != ({"position": "absolute"} if control else {"position": "absolute", "display": "none"})):
        raise ValueError("unexpected absolute separator")
    offset, = root["offsets"]
    raw = root["text"]
    return case(root["line"], "reftest", css, "item-text", context=dict(width=784, split=offset),
                underlying="static-span" if control else "reveal-span", to=raw,
                children=[_text(raw[:offset].strip()), dict(absolute=True), _text(raw[offset:].strip())])


def pair(grid, name, ref):
    if name in SIMPLE:
        if ref != SIMPLE[name]:
            raise ValueError("wrong anonymous reference")
        test, target = _read(grid, name), _read(grid, ref)
        if test.nodes[0]["text"] != target.nodes[0]["text"]:
            raise ValueError("different anonymous captions")
        return _anonymous(test, name == ANON, False) | dict(
            reference=ref, reference_case=_anonymous(target, name == ANON, True))
    if name not in NAMES or ref != (GRID_REF if name == MERGE else BLOCK_REF):
        raise ValueError("unexpected item mutation reference")
    test, target = _read(grid, name), _read(grid, ref)
    if name == MERGE:
        if test.nodes[0]["text"] != target.nodes[0]["text"]:
            raise ValueError("different anonymous item captions")
        row, reference = _merge(test, True), _merge(target, False)
    else:
        block, = target.nodes
        if block["tag"] != "div" or declarations(block["attrs"]["style"]) != {"background": "grey"}:
            raise ValueError("expected a grey reference block")
        row = _replace(test, name == SVG)
        reference = case(block["line"], "reftest", property="item-text", underlying="block",
                         context=dict(width=784, fill_r=128, fill_g=128, fill_b=128),
                         children=[_text(block["text"])])
    return row | dict(reference=ref, reference_case=reference)
