"""Translate the pinned cross-SVG invalidation program without browser geometry."""
from hashlib import sha256
import re
from xml.etree import ElementTree

from .parsing_cases import case

NAME = "observer-chain-crash.html"
DIGEST = "4a4e422a5e77606df6b0c5a991e920d289a6bbe57fde588928a8be975db4f6f4"
_FRAME = "await new Promise(resolve => requestAnimationFrame(resolve));"
_PROGRAM = re.compile(
    r'\s*async function run\(\) \{\s*const grid = document\.getElementById\("(\w+)"\);\s*'
    r'grid\.getBoundingClientRect\(\);\s*((?:' + re.escape(_FRAME) + r'\s*){2})'
    r'document\.getElementById\("(\w+)"\)\.firstChild\.data \+= "([a-z])";\s*'
    r'grid\.getBoundingClientRect\(\);\s*document\.documentElement\.className = "";\s*'
    r'\}\s*run\(\);\s*')


def request(grid):
    data = (grid / NAME).read_bytes()
    if sha256(data).hexdigest() != DIGEST:
        raise ValueError("unreviewed SVG resource observer program")
    # Only this digest-checked HTML subset is also XML after the doctype.
    source = data.decode()
    page = ElementTree.fromstring(source[source.index("<html"):])
    style, drawing, host, script = page
    item, sibling = host
    program = _PROGRAM.fullmatch(script.text)
    rule = re.fullmatch(r"\s*#(\w+)\{([^{}]+)\}\s*", style.text)
    if (not program or not rule or not program[1] == rule[1] == host.get("id") or
            program[3] != sibling.get("id") or not sibling.text or len(sibling) or
            drawing.tag != "svg" or len(item) != 1 or item[0].tag != "svg"):
        raise ValueError("unexpected observer tree or mutation target")
    text_path, = item.iter("textPath")
    nodes = []

    def visit(element, parent=0):
        # The private wire format carries id, payload and the actual
        # document parent. Resolve fragments natively, not by source order.
        tag = element.tag
        node = dict(declarations=element.get("id", ""), parent=parent)
        node[tag] = True
        if tag == "svg":
            node["template"] = ElementTree.tostring(element, encoding="unicode").strip()
        elif tag == "path":
            contour = re.fullmatch(r"M0 0H(\d+)V(\d+)H0Z", element.get("d", ""))
            if not contour:
                raise ValueError("unsupported text path geometry")
            node.update(template=element.get("fill"), horizontal=int(contour[1]), vertical=int(contour[2]))
        elif tag in ("linearGradient", "textPath"):
            node["template"] = element.get("href")
        elif element is sibling:
            node["template"] = element.text
        nodes.append(node)
        index = len(nodes)
        for child in element:
            visit(child, index)

    visit(drawing)
    visit(host)
    frame = dict(declarations=program[1], template=program[3], available_width=784,
                 frames=program[2].count(_FRAME), viewport_width=800, viewport_height=600)
    return case(source.count("\n", 0, source.index("<div")) + 1, "crash", rule[2],
                "svg-observers", "no crash", context=frame, children=nodes,
                underlying=text_path.text, to=program[4],
                adaptation="same-document SVG resource observers; two native paint frames "
                           "(not browser rAF), retained sibling text mutation and Grid flush")
