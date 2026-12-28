"""Inert scripts for retained Grid item positioning and absolute insertion."""
import re

from . import boxes, diagram, reference
from .reftest_header import DiagramFixture, caption, stylesheet

PATH = re.compile(r"(abspos/grid-positioned-item-dynamic-change|grid-items/grid-item-dynamic-abspos-child)"
                  r"-00([1-467])\.html")
_INSERT = """requestAnimationFrame(() => requestAnimationFrame(() => {
const abspos = document.createElement("div");
abspos.className = "abspos";
document.getElementById("item").appendChild(abspos);
document.documentElement.classList.remove("reftest-wait");
}));"""
_WAIT = "document.documentElement.classList.remove('reftest-wait');"
_ITEM = 'var item = document.getElementById("item");'
_MOVES = """document.body.offsetLeft;
var item = document.getElementById("item");
item.style.gridColumn = "2 / 3";
item.style.gridRow = "2 / 3";"""
_CHANGES = {
    "1": ("item", None, _MOVES, "grid-column:2 / 3;grid-row:2 / 3"),
    "2": ("item", None, _MOVES, "grid-column:2 / 3;grid-row:2 / 3"),
    "3": ("item", "updatePositionType", f'document.body.offsetLeft;\n{_ITEM}\nitem.style.position= "absolute";',
          "position:absolute"),
    "4": ("abspos", "updatePosition", """document.body.offsetTop;
document.getElementById('abspos').style.top = '15px';
document.getElementById('abspos').style.left = '15px';""", "top:15px;left:15px"),
    "6": ("target", None, "document.body.offsetTop;\ndocument.getElementById('target').style.height = '75px';",
          "height:75px"),
    "7": ("item", None, f"document.body.offsetLeft;\n{_ITEM}\nitem.style.height = '50px';", "height:50px"),
}


class _Document(DiagramFixture):
    tags = {"div", "strong", "p"}
    seen = False

    def handle_starttag(self, tag, attrs):
        if (self.seen or len(attrs) != len(dict(attrs)) or tag in self.document_attrs or
                any(k.startswith("on") and (tag, k) != ("body", "onload") for k, _ in attrs) or
                tag == "script" and (attrs or self.stack) or tag in ("img", "canvas") or
                tag in self.tags and dict(attrs).keys() - {"id", "class", "style"} or
                tag == "style" and attrs):
            raise ValueError("unexpected positioned mutation markup")
        if tag == "script":
            self.seen = True
        super().handle_starttag(tag, attrs)


def source(path, grid):
    file = PATH.fullmatch(path.relative_to(grid).as_posix())
    doc = _Document(path, grid)
    if (not file or doc.stack or doc.loose_text or doc.special or not doc.seen or
            len(doc.scripts) != 1 or len(doc.css) != 1):
        raise ValueError("incomplete positioned mutation")
    insert, num = file[1].startswith("grid-items/"), file[2]
    if insert:
        target, program, change = "item", _INSERT, "append"
        attrs = {"html": {"class": "reftest-wait"}}
    else:
        target, handler, program, change = _CHANGES[num]
        program += "\n" + _WAIT
        attrs = {"html": {"class": "reftest-wait", "lang": "en"}}
        if handler:
            program = "function " + handler + "() {\n" + program + "\n}"
            attrs["body"] = {"onload": handler + "()"}
        elif num == "6":
            attrs = {"html": {"lang": "en"}, "body": {}}
    script = "\n".join(x.strip(" \t") for x in doc.scripts[0].split("\n") if x.strip(" \t"))
    if doc.document_attrs != attrs or program != script:
        raise ValueError("unexpected positioned mutation program")
    css = stylesheet(doc.css)
    # ID and class selectors only: insertion and removal of the wait
    # class must not change the style of any existing node.
    if (not re.fullmatch(r"(?:\s*[.#][\w-]+\s*\{[\w\s:;/%.-]*\}\s*)+", css)
            or "reftest-wait" in css or any("!" in n["attrs"].get("style", "") for n in doc.nodes)):
        raise ValueError("unsupported mutation cascade")
    targets = [i for i, n in enumerate(doc.nodes) if n["attrs"].get("id") == target]
    if len(targets) != 1:
        raise ValueError("missing or duplicate positioned target")
    if insert:
        doc.nodes.append(dict(tag="div", parent=targets[0], text="", line=doc.nodes[-1]["line"],
                              attrs={"class": "abspos"}))
    return dict(selector="*", nodes=doc.nodes, css=css, images={}, check_wrapper=True,
                position_mutation=(targets[0], change))


def _insert(ns, ss, ref, css, name, i, build):
    target = i+1
    host, leaf = ss[target], ss[-1]
    if (len(ns)-i not in (3, 4) or any(n["parent"] != target for n in ns[target+1:]) or
            host.get("position") != "relative" or host.get("display", "block") not in ("block", "grid", "flex")
            or host.keys() - {"selected", "display", "position", "background-color", "box-sizing", "max-height",
                              "grid-template-rows"} - reference.BORDER or
            leaf.get("position") != "absolute" or leaf.keys() - {"position", "selected", *reference.SIDES} or
            any(not v.endswith("px") for k, v in leaf.items() if k in reference.SIDES)):
        raise ValueError("unsupported absolute insertion tree")
    # Only empty default flex containers and plain, horizontal blocks are
    # handled here. Keep the original formatting context on the native side.
    flex = host.get("display") == "flex"
    if flex and (len(ns)-i != 3 or leaf.keys() & set(reference.SIDES) or
                 host.keys() - {"selected", "position", "display", "background-color"}):
        raise ValueError("expected an empty row flex host")
    if len(ns)-i == 4:
        sibling = ss[-2]
        if ("display" in host or sibling.keys() - {"width", "height", "background-color", "selected"} or
                sibling.get("width") != "100%" or sibling.get("height") != "100%"):
            raise ValueError("unexpected sibling of inserted child")
    plain = [*ss[:target], {k: v for k, v in host.items() if not (flex and k == "display")}]
    row = build(ns[:target+1], plain, ref, css, name)
    box, = row["children"]
    box.update(item_position_host=True, insert_flex=flex, children=[])
    for n, s in zip(ns[target+1:], ss[target+1:], strict=True):
        child = boxes.dimensions(s)
        diagram.decorate(n, s, child, False)
        box["children"].append(child)
    row["property"] = "insert-absolute"
    return row


def request(ns, ss, ref, css, name, mutation, build):
    target, change = mutation
    _, i = caption(ns, ss)
    if (not i < target < len(ns) or ss[i].get("display") not in ("grid", "inline-grid")
            or any(n["tag"] != "div" or n["text"].strip(reference.SPACE) for n in ns[i:])
            or ns[i+1]["parent"] != i):
        raise ValueError("unsupported positioning context")
    if change == "append":
        if target != i+1:
            raise ValueError("unexpected insertion target")
        return _insert(ns, ss, ref, css, name, i, build)
    nested = ns[target]["parent"] != i
    parent = ns[target]["parent"] if nested else target
    if (not i < parent <= target or nested and target != parent+1 or
            any(n["parent"] != i for j, n in enumerate(ns[i+1:], i+1) if j != target)):
        raise ValueError("ambiguous positioned descendant")
    if change == "position:absolute":
        if ss[i].keys() & {"position", "direction", "writing-mode"} or ss[target].keys() - {
                "width", "height", "selected", "background-color"} or not all(
                ss[target].get(k, "").endswith("px") for k in ("width", "height")):
            raise ValueError("unexpected external positioning context")
    elif ss[i].get("position") != "relative":
        raise ValueError("missing positioned Grid")
    if nested and change.startswith("height:"):
        if ss[target].keys() - {"selected"}:
            raise ValueError("expected an undecorated collapsing child")
        row = build(ns[:target]+ns[target+1:], ss[:target]+ss[target+1:], ref, css, name)
        row["context"]["changed_child_height"] = boxes.px(change.split(":")[1])
    else:
        row = build(ns, ss, ref, css, name)
        if nested:
            if not row["children"][parent-i-1].get("block_anchor"):
                raise ValueError("missing Grid positioning anchor")
            row["context"]["change_descendant"] = True
    row["context"]["change_index"] = parent-i-1
    row.update(property="position-update", to=change)
    return row
