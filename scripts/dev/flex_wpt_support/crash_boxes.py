"""Input-only native tree programs, with trailing anonymous text and optional removal."""
import re

from .geometry_text import text_fields
from .box_request import _tree

_FLEX = {"display", "flex-flow", "flex-direction", "flex-wrap", "flex-basis",
         "flex-shrink", "align-items", "visibility", "writing-mode"}
_SIDES = ("left", "right", "top", "bottom")

def pixels(value):
    if value == "0":
        return 0
    number, unit = re.fullmatch(r"(-?[\d.]+)(px|em)", value).groups()
    return float(number) * (16 if unit == "em" else 1)


def fields(node):
    box, css = {}, []
    style = node["style"]
    if style.get("display") in ("flex", "inline-flex"):
        box["flex"] = True
    for prop, value in style.items():
        if prop in _FLEX:
            css.append(f"{prop}: {value};")
        elif prop == "width" and value.endswith("%"):
            box["width_percent"] = float(value[:-1])
        elif prop == "min-height" and value == "0":
            box["min_height"] = 0
        elif prop == "margin":
            box.update({"margin_" + side: pixels(value) for side in _SIDES})
        elif prop in ("width", "height", "min-height") and value == "min-content":
            box[prop.replace("-", "_") + "_min_content"] = True
        elif prop in ("width", "height", "min-width", "max-width", "margin-left"):
            box[prop.replace("-", "_")] = pixels(value)
        elif prop == "padding-bottom":
            if value.endswith("%"):
                box["padding_percent_bottom"] = float(value[:-1])
            else:
                box["padding_bottom"] = pixels(value)
        elif prop == "border-style" and value == "inset":
            box.update({"border_" + side: 3 for side in _SIDES})  # initial medium border
        elif prop in ("margin-block-start", "margin-block-end"):
            box["margin_top" if prop.endswith("start") else "margin_bottom"] = pixels(value)
        elif prop == "line-height" and node["text"].strip():
            continue  # Passed to the native text measurer below.
        elif prop == "position" and value == "absolute":
            box["absolute"] = True
        elif prop == "position" and value == "relative":
            box["positioned"] = True
        elif prop == "float" and value == "left":
            box.update(float_left=True, shrink_to_fit=True)
        elif prop == "overflow" and value in ("auto", "hidden"):
            box.update(scrollable_x=True, scrollable_y=True)
        elif prop == "aspect-ratio" and value == "1/1":
            box["ratio"] = 1
        else:
            raise ValueError("unsupported crash declaration: " + prop)
    box["style"] = " ".join(css)
    return box

def request(root):
    output = list(root.get("available", ["784", "-1"]))
    nodes = runs = removals = 0
    events = []

    def visit(node):
        nonlocal nodes, runs, removals
        box = fields(node)
        host = node.get("host", [])
        if node.get("control"):
            box.update(flex=True, flex_button=True, shrink_to_fit=True)
        if host and host[0] in ("@button", "@scroll-auto", "@move-first", "@gutter-x", "@gutter-both"):
            events.append(host[0][1:])
        if not nodes and node.get("block_host"):
            box["block_host"] = True
        elif not nodes and not box.get("flex"):
            raise ValueError("expected native flex root")
        children = node["children"]
        leading = "prefix" in node
        text = node["prefix"] if leading else node["text"]
        if text and not box.get("flex") and host[:1] != ["@move-first"]:
            text = text.strip()
            if text and children:
                raise ValueError("mixed block content")
            if text:
                box.update(text_fields(dict(text=text, default_family="Times New Roman"), node["style"]))
                runs += 1
                text = ""
        if text:
            runs += 1
        remove = node.get("remove", -1)
        if remove >= 0:
            removals += 1
        nodes += 1
        css, count, _, *props = _tree(box)
        token = ("+" if leading else "") + (text.encode().hex() or "-")
        output.extend([css, count, str(len(children)), *props, *host, str(remove), token])
        for child in children:
            visit(child)

    visit(root)
    layouts = 1 + removals + events.count("move-first")
    return " ".join(output), " ".join([f"{nodes} {runs} {layouts} {removals}", *events])
