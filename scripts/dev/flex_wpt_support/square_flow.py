"""Keep ordinary containing blocks in the native tree across mutation steps."""
from collections import Counter
import re

from .geometry_boxes import FLEX
from .reference_blocks import BODY_WIDTH


def deferred_sizes(n, s, parent, b, root):
    # Some draft functions are still dropped by CSSOM. Preserve their
    # actual inline tokens for the native parser, including calc().
    for field, raw in re.findall(r"(flex-basis|flex|width|height)\s*:\s*([^;]+)",
                                 n["attrs"].get("style", "")):
        if re.search(r"\b(stretch|fit-content)\(", raw):
            if field in ("width", "height"):
                main = "height" if parent.get("flex-direction", "").startswith("column") else "width"
                if field != main or "flex-basis" in s or root:
                    raise ValueError("sizing function is not the automatic flex basis")
                field = "flex-basis"
            b["style"] += ";" + field + ":" + raw


def _proxy(style):
    # A single non-stretched item hosts the normal block formatter. Its
    # block-size stays auto unless authored. Floats use intrinsic sizing.
    if any(k.startswith("margin-") for k in style) or style.keys() & {"left", "right", "top", "bottom"}:
        raise ValueError("positioned or margined block wrapper")
    outer = {"display": "flex", "align-items": "start", "width": f"{BODY_WIDTH}px"}
    child = dict(style)
    if style.get("position") == "absolute":
        outer["position"] = child.pop("position")
        if "z-index" in child:
            outer["z-index"] = child.pop("z-index")
    elif "z-index" in child:
        raise ValueError("stacking block wrapper")
    if style.get("float") not in (None, "left"):
        raise ValueError("unsupported floating wrapper")
    if style.get("float") == "left":
        outer["float"] = child.pop("float")
        child.setdefault("width", "fit-content")
    elif "width" not in child:
        if any(k.startswith(("border-", "padding-")) for k in child):
            raise ValueError("decorated auto-width wrapper")
        child["width"] = "100%"
    if any(k.startswith("flex-") for k in child):
        raise ValueError("inactive flex properties on ordinary block")
    child["flex-shrink"] = "0"
    child.setdefault("min-width", "0px")
    return outer, child


def flow(first, nodes, styles, images):
    styles = list(styles)
    # A block inside a bare inline splits the inline. With no text,
    # decorations or siblings the resulting anonymous fragments are empty.
    children = Counter(n["parent"] for n in nodes)
    out, css, assets = nodes[:first], styles[:first], {}
    ids = {-1: -1}
    for i in range(first, len(nodes)):
        n, s = nodes[i], styles[i]
        if n["text"].strip(" \t\r\n\f") and (children[i] or s.get("display") in FLEX or
                s.get("color") != "rgba(0, 0, 0, 0)" and not (
                    s.get("font-family") == "Ahem" and s.get("color") == s.get("background-color") and
                    re.fullmatch(r"[A-Z]+(?: [A-Z]+)*|[a-z]\d", n["text"]))):
            raise ValueError("visible or mixed inline text")
        p = ids[n["parent"]]
        if n["tag"] == "span" and s.get("display") == "inline" and children[i] == 1:
            if s.keys() <= {"display", "selected"} and styles[i+1].get("display", "block") == "block":
                ids[i] = p
                continue
            if (s.keys() <= {"display", "selected", "margin-left", "line-height"} and
                    styles[i+1].get("display") == "inline-block" and "margin-left" in s and
                    "margin-left" not in styles[i+1] and p >= 0 and children[n["parent"]] == 1):
                # Transfer the leading inline advance onto the sole atom.
                ids[i] = p
                styles[i+1] = dict(styles[i+1], **{"margin-left": s["margin-left"]})
                continue
        if s.get("display") == "grid":
            s = dict(s, **{"native-grid-root": True})
        if p < 0 and children[i] and s.get("display", "block") == "block":
            outer, s = _proxy(s)
            p = len(out)
            out.append(dict(tag="div", text="", parent=-1, attrs={}, flow_proxy=True))
            css.append(outer)
        if p >= 0 and css[p].get("display") in FLEX and s.get("vertical-align") == "top":
            # CSS Flexbox §4: vertical-align has no effect on a flex item.
            s = {k: v for k, v in s.items() if k != "vertical-align"}
        if s.get("display") == "flow-root" and children[i] and all(
                styles[j].get("float") == "left" for j in range(i+1, len(nodes)) if nodes[j]["parent"] == i):
            # Native block flow already contains the floats it formats.
            s = dict(s, display="block")
        ids[i] = len(out)
        if i in images:
            assets[len(out)] = images[i]
        out.append(dict(n, parent=p))
        css.append(s)
    if not any(s.get("display") in FLEX and not n.get("flow_proxy") for n, s in zip(out, css, strict=True)):
        raise ValueError("no CSS Flex subject")
    return out, css, assets


def float_basis(box, style, layers):
    # A following block formatting context avoids a preceding left float.
    # Only the fixed, single external float has a known exclusion width.
    if not layers or not layers[-1]["floating"] or style.get("float"):
        return
    previous = layers[-1]
    if ("fixed" not in previous or previous["offset"] != [0]*4 or
            any(item["floating"] for item in layers[:-1])):
        raise ValueError("complex float exclusion")
    if "available_width" in box:
        box["available_width"] = max(0, box["available_width"] - previous["fixed"][2])
