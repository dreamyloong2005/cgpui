"""Class-toggle reftests: cascade two states and compare with a separate static grid."""
import re

from . import cascade, diagram, reference, viewport
from .reftest_header import DiagramFixture, stylesheet

PATH = re.compile(r"grid-items/grid-item-rel-pos-00[12]\.html")
_SCRIPT = """document.body.offsetHeight;
let grid = document.querySelector('.grid');
grid.classList.remove('offset')
document.body.offsetHeight;
grid.classList.add('offset')"""


class Offset(DiagramFixture):
    tags = DiagramFixture.tags | {"even"}

    def handle_starttag(self, tag, attrs):
        if tag == "script":
            if attrs or self.scripts or self.stack or len(self.nodes) != 10:
                raise ValueError("unexpected offset script")
        elif any(k.startswith("on") for k, _ in attrs):
            raise ValueError("unexpected event handler")
        super().handle_starttag(tag, attrs)


def source(path, grid, dynamic):
    doc = Offset(path, grid)
    scripts = ["\n".join(s.strip() for s in script.strip().splitlines()) for script in doc.scripts]
    if (doc.stack or doc.special or doc.document_attrs or doc.loose_text or
            doc.executable != dynamic or scripts != ([_SCRIPT] if dynamic else []) or
            [n["tag"] for n in doc.nodes] != ["div"] + ["span"]*3 + ["even"]*3 + ["span"]*3 or
            doc.nodes[0]["attrs"] != {"class": "grid offset"} or
            any(n["text"].strip(reference.SPACE) or j and (n["parent"] or n["attrs"])
                for j, n in enumerate(doc.nodes))):
        raise ValueError("unexpected relative offset program")
    return dict(selector="*", css=stylesheet(doc.css), nodes=doc.nodes, check_wrapper=True)


def pair(grid, name, ref, browser):
    test = source(grid/name, grid, True)
    target = source(grid/ref, grid, False)
    nodes = test["nodes"]
    removed = test | dict(nodes=[nodes[0] | dict(attrs={"class": "grid"}), *nodes[1:]])
    a, b, c = cascade.computed_styles([test, removed, target], browser)
    if any(viewport.origin(s) is not False for s in (a, b, c)):
        raise ValueError("unexpected offset document margins")
    changed = [i for i in range(len(a)) if a[i] != b[i]]
    if changed != [4, 5, 6] or any(a[i].get("position") != "relative" or
                                  not re.fullmatch(r"[1-9]\d*%", a[i].get("left", "")) or
                                  a[i] | {"left": "0px"} != b[i] for i in changed):
        raise ValueError("expected left-only relative position toggle")
    b, _ = diagram.paired_margins(b, 0, c, 0, False)
    a, c = diagram.paired_margins(a, 0, c, 0, False)
    row = diagram.request(nodes, a, 0)
    middle = diagram.request(removed["nodes"], b, 0)
    css = {middle["children"][i-1]["declarations"] for i in changed}
    if len(css) != 1:
        raise ValueError("different alternate declarations")
    for i in changed:
        row["children"][i-1]["offset_target"] = True
    return row | dict(property="toggle-left", underlying=css.pop(), reference=ref,
                      reference_case=diagram.request(target["nodes"], c, 0))
