"""Same-element transform mutation and CSSOM View scroll extent assertions."""
import re

from .boxes import px
from .definition_sources import Statements
from .fixtures import Fixture
from .harness_boxes import grid_style
from .harness_sources import declarations
from .parsing_cases import case
from .parsing_literals import unquote


class ScrollSource(Fixture):
    def __init__(self, path):
        self.programs = []
        super().__init__(path, path.parents[1])
        if self.stack or self.loose_text or self.document_attrs:
            raise ValueError("unexpected scroll document")

    def handle_starttag(self, tag, attrs):
        if (tag not in {"script", "link", "meta", "title", "div", "style"} or
                any(k.startswith("on") for k, _ in attrs) or
                (tag == "div" and set(dict(attrs)) - {"class", "style"}) or
                (tag == "link" and dict(attrs).get("rel") != "help")):
            raise ValueError("unexpected scrollbar DOM")
        super().handle_starttag(tag, attrs)

    def handle_data(self, data):
        if self.special == "script":
            self.programs.append((self.getpos()[0], data))
        super().handle_data(data)


def _program(line, source):
    script = Statements(source, line)
    script.expect('for(const scroller of document.querySelectorAll(".scroller")){test(()=>{')
    line = script.lines[script.pos]
    expected = []
    for phase in range(2):
        if phase:
            script.expect("scroller.firstElementChild.style.transform=")
            move = re.fullmatch(r"translateX\((-?\d+)px\)", unquote(script.pop()))
            if not move:
                raise ValueError("expected integer translateX")
            script.expect(";")
        for axis in ("Width", "Height"):
            script.expect("assert_equals(scroller.scroll" + axis + ",")
            number = script.pop()
            if not number.isdecimal():
                raise ValueError("expected integer CSS pixels")
            expected.append(number)
            script.expect(",")
            unquote(script.pop())
            script.expect(");")
    script.expect("},")
    if script.pop() != "`overflow: ${scroller.style.overflow}`":
        raise ValueError("unexpected overflow label")
    script.expect(");}")
    if script.pos != len(script.tokens):
        raise ValueError("unknown trailing statements")
    return line, " ".join(expected), "none\x1e" + move[1]


def extract(path):
    doc = ScrollSource(path)
    program, = doc.programs
    line, expected, phases = _program(*program)
    match = re.fullmatch(r"\s*\.scroller\s*\{([^{}]+)}\s*\.scroller\s*>\s*div\s*\{([^{}]+)}\s*",
                         "\n".join(doc.css))
    if not match:
        raise ValueError("unsupported scroll stylesheet")
    grid, child = map(declarations, match.groups())
    if (set(grid) != {"display", "grid-template-rows", "grid-template-columns", "width",
                      "height", "padding"} or grid["display"] != "grid" or
            set(child) != {"width", "height"}):
        raise ValueError("unexpected overflow declarations")
    # With both tracks larger than the fixed viewport, scrollbar gutters
    # cannot affect their size. Both overflow modes clip this scroll box.
    if (px(grid["grid-template-columns"]) <= px(grid["width"]) or
            px(grid["grid-template-rows"]) <= px(grid["height"])):
        raise ValueError("need overflowing fixed-size tracks")
    padding = px(grid["padding"])
    context = dict(width=px(grid["width"]), height=px(grid["height"]), hidden=True,
                   **{"padding_" + k: padding for k in ("left", "right", "top", "bottom")})
    for i, node in enumerate(doc.nodes):
        if node["tag"] != "div" or node["text"].strip():
            raise ValueError("unknown descendant in scroll test")
        if i % 2:
            if node["parent"] != i - 1 or node["attrs"]:
                raise ValueError("expected an empty grid item")
            continue
        attrs = node["attrs"]
        if (i + 1 == len(doc.nodes) or node["parent"] != -1 or attrs.get("class") != "scroller"):
            raise ValueError("expected a scroller and one child")
        inline = declarations(attrs["style"])
        if inline not in ({"overflow": "auto"}, {"overflow": "hidden"}):
            raise ValueError("unknown overflow mode")
        yield case(line, "relayout", grid_style(grid), "translate-x", expected,
                   phases=2, to=phases, context=context, overflow=inline["overflow"],
                   children=[dict(width=px(child["width"]), height=px(child["height"]))])
