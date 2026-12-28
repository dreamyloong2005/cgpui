"""SVG root intrinsic sizing only. Never fetch or paint SVG resources."""
import re

SVG = "http://www.w3.org/2000/svg"


def svg_root(node, attrs):
    if attrs.get("xmlns", SVG) != SVG or attrs.keys() - node["attrs"].keys() - {"xmlns", "viewbox"}:
        raise ValueError("unsupported SVG sizing attributes")
    if "viewbox" in attrs:
        match = re.fullmatch(r"0 0 ([1-9]\d{0,3}) ([1-9]\d{0,3})", attrs["viewbox"])
        if not match:
            raise ValueError("expected a positive SVG viewBox")
        # The values are the source aspect ratio, NOT intrinsic CSS sizes.
        box = dict(svg_ratio_only=True, image_width=int(match[1]), image_height=int(match[2]))
    else:
        # CSS Images default object size, with no transferable intrinsic ratio.
        box = dict(svg_no_ratio=True, image_width=300, image_height=150)
    node.update(empty_svg=SVG, image=box)


def decorative_rect(root, attrs):
    if (attrs.keys() != {"x", "y", "width", "height", "fill"} or
            not all(re.fullmatch(r"\d{1,4}", attrs[k]) for k in ("x", "y", "width", "height")) or
            not re.fullmatch("[a-z]+", attrs["fill"]) or root.get("decorative_rect")):
        raise ValueError("expected one purely decorative SVG rectangle")
    root["decorative_rect"] = True
