"""Invisible resource pixels are not a substitute for a native draw."""

CLEAR = {"blank-canvas", "blank-svg", "transparent", "loaded-png"}


def annotate(stages, images):
    # Only called after full parsing of the DOM, mutations and image loads.
    # An unrecognized image with no color evidence is NOT deemed transparent.
    for nodes in stages:
        for i, n in enumerate(nodes):
            if "image" not in n or n.get("offsets") or n["text"].strip():
                continue
            if n["tag"] == "canvas":
                n["image_source"] = "blank-canvas"
            elif n["tag"] == "svg" and n.get("empty_svg") and not n.get("svg_rect"):
                n["image_source"] = "blank-svg"
            elif n["tag"] == "img" and i in images:
                n["image_source"] = "transparent" if images[i] is None else "opaque"


def attach(node, style, box, ink, rgb):
    source = node.get("image_source")
    if source not in CLEAR and not (source == "opaque" and style.get("opacity") == "0"):
        return
    if any(key.startswith(("padding-", "border-")) for key in style) or "background-image" in style:
        raise ValueError("decorated invisible image")
    if source == "opaque":
        if rgb is None or "background-color" in style or ink["fill"] is not None:
            raise ValueError("unverified zero-opacity image")
        box["image_opacity"] = 0
    elif rgb is not None:
        raise ValueError("nonempty transparent image")
    elif ink["fill"] is not None:
        box["image_background"] = ink["fill"]
    ink.update(bitmap=True, source=source, resource_rgb=rgb)


def verify(asset, box, frame):
    if asset["rgb"] is not None and asset["opacity"] != 0:
        return
    # Missing/shifted invisible content would not be caught by a pixel diff.
    if asset["bounds"] != frame or box.get("clip_overflow") and asset["clip"] != tuple(frame):
        raise ValueError("wrong bounds or clip for invisible image")
