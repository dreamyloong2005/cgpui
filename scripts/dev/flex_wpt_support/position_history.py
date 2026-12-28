"""Reflow a scroll host after innerText adds line breaks; compare the pinned br control."""
import re
from .position_style import dimensions, px


def _change(doc):
    script, = doc.scripts
    change = re.fullmatch(
        r"\s*onload\s*=\s*function\(\)\s*\{\s*var\s+(\w+)\s*=\s*document\.getElementById\('(\w+)'\);"
        r"\s*\1\.offsetWidth;\s*\1\.innerText\s*=\s*'((?:\\n)+)';\s*\};\s*", script)
    if not change:
        raise ValueError("unsupported innerText mutation")
    return change[2], len(change[3]) // 2


def _tree(node, target, breaks, state):
    css = dict(node["style"])
    children = node["children"]
    if node.get("text") or node["tag"] != "div":
        raise ValueError("unsupported scroll host content")
    extra = {}
    index = state["index"]
    state["index"] += 1
    if css.get("position") == "relative":
        if css.pop("overflow-y") != "auto" or "root" in state:
            raise ValueError("unexpected relative containing block")
        css.pop("position")
        state["root"] = index
        extra.update(relative_container=True, scrollable_x=True, scrollable_y=True, positioned=True)
    if node["attrs"].get("id") == target:
        if css or children or "history" in state:
            raise ValueError("invalid history element")
        state["history"] = index
        state["index"] += 1
        # One zero-advance run per empty line, with the harness default normal line height.
        return dict(children=[_lines(breaks)])
    box, paint = dimensions(css, child=True)
    if paint["fill"] is not None or paint["borders"]:
        raise ValueError("unexpected painted scroll contents")
    if box.get("absolute"):
        if children or "abs" in state:
            raise ValueError("expected a positioned leaf")
        state["abs"] = index
    if css.get("display") == "flex":
        extra["flex"] = True
    return dict(box, **extra, children=[_tree(c, target, breaks, state) for c in children])


def _lines(n):
    fields = dict(line_height=19.2 if n else 0, min_content=0, max_content=0, word_0=0)
    for i in range(1, n):
        fields[f"word_{2*i-1}"] = -2
        fields[f"word_{2*i}"] = 0
    return fields


def history(test, reference):
    target, count = _change(test)
    control, = reference.roots
    s = control["style"]
    if (reference.body or reference.scripts or control.get("text") or
            s.keys() != {"overflow-x", "overflow-y", "height", "width"} or
            s["overflow-x"] != "hidden" or s["overflow-y"] != "scroll" or
            not all(c["tag"] == "br" and not c["style"] for c in control["children"])):
        raise ValueError("unsupported scroll reference")
    root, = test.roots
    if test.body.keys() != {"width", "height"} or root["style"].get("display") != "flex":
        raise ValueError("expected definite body and block-level flex")
    boxes = []
    for n in (0, count):
        state = dict(index=0)
        tree = _tree(root, target, n, state)
        tree.update(available_width=px(test.body["width"]), available_height=px(test.body["height"]))
        boxes.append(tree)
    expected = [px(s["width"]), px(s["height"]), len(control["children"])]
    return dict(before=[boxes[0]], boxes=[boxes[1]], expected=expected, indices=state,
                comparison="positioned-scroll-reflow")


def compare(case, results):
    frames, = results
    ids = case["indices"]
    root, history, absolute = [frames[ids[k]] for k in ("root", "history", "abs")]
    w, h, lines = case["expected"]
    ok = (root == [0, 0, w, h] and history[:3] == [0, 0, w] and history[3] > h
          and abs(history[3] - lines * 19.2) < .01 and absolute[:3] == [0, 0, w]
          and 0 < absolute[3] <= h and all(x >= 0 and x + width <= w for x, _, width, _ in frames))
    return dict(status="passed" if ok else "failed", actual=results)


def scroll(case):
    width, height, _ = case["expected"]
    checks = [dict(target=0, axis=0, operation="client"), dict(target=0, axis=0, operation="offset", value=width),
              dict(target=0, axis=1, operation="offset", value=height)]
    return dict(kind="scroll", name=case["name"] + " scrollport", reference=case["reference"],
                box=case["boxes"][0], indices=[case["indices"]["root"]], expected=checks)
