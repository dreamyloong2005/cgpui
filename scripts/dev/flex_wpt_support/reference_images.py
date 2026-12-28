"""Cross-size-constrained images vs explicit block and float references."""
import re
from . import replaced_styles

from .geometry_bitmap import png_dimensions
from .position_source import Source, cascade
from .position_style import dimensions
from .reference_source import local_pair

TARGET = re.compile(r"flexbox-min-(?:width|height)-auto-002[abc]\.html")


class Images(Source):
    def handle_starttag(self, tag, attrs):
        if tag != "img":
            return super().handle_starttag(tag, attrs)
        data = dict(attrs)
        if (len(attrs) != len(data) or data.keys() - {"src", "alt", "style"}
                or not re.fullmatch(r"support/[\w-]+\.png", data["src"])):
            raise ValueError("expected a local WPT PNG")
        super().handle_starttag("item", [(k, v) for k, v in attrs if k == "style"])
        self.stack[-1]["src"] = data["src"]
        super().handle_endtag("item")


def _read(path, url):
    page = Images(path, url)
    if page.scripts or page.caption:
        raise ValueError("non-static image test")
    page.styles = [re.sub(r"\bimg(?=\s*\{)", "item", css) for css in page.styles]
    cascade(page)
    return page


def _pair(folder, host, control):
    item, = host["children"]
    style = host["style"]
    vertical = style.get("flex-direction", "row") == "column"
    main, gap = ("height", "margin-right") if vertical else ("width", "margin-bottom")
    if (style.get("display") != "flex" or style.get("float") != ("left" if vertical else None)
            or style.keys() - {"display", "flex-direction", "float", "max-width", main, gap}
            or control["children"] or item["src"] != control["src"]):
        raise ValueError("unsupported image panel")
    allowed = {"width", "height", "min-width", "min-height", "max-width", "max-height", "border", "flex-basis"}
    if item["style"].keys() - allowed:
        raise ValueError("unsupported image item")
    outer, _ = dimensions(style)
    child, paint = dimensions(item["style"], child=True)
    child.update(png_dimensions(folder / item["src"]))
    if vertical:
        outer["shrink_to_fit"] = True
    ref = control["style"]
    key, value = ("float", "left") if vertical else ("display", "block")
    if ref.keys() != {"width", "height", "border", key, gap} or ref[key] != value or style[gap] != ref[gap]:
        raise ValueError("image reference flow differs")
    block, check = dimensions(ref)
    if paint != check:
        raise ValueError("reference border differs")
    width = block["width"] + block["border_left"] + block["border_right"]
    height = block["height"] + block["border_top"] + block["border_bottom"]
    # The reference omits the transparent host, so only its cross size is
    # observable as the advance to the next image. Every image edge is checked.
    host_frame = [0, 0, width, None] if vertical else [0, 0, None, height]
    return dict(outer, children=[child]), [host_frame, [0, 0, width, height]]


def collect(path, row, ref):
    try:
        test, reference = local_pair(path, row, ref, _read)
        boxes, expected, subjects, controls = [], [], [], []
        for host, control in zip(test.roots, reference.roots, strict=True):
            box, frames = _pair(path.parent, host, control)
            boxes.append(box)
            expected.append(frames)
            subjects.append(replaced_styles.image(path.parent, host, host["children"][0]))
            controls.append(replaced_styles.image(path.parent, None, control))
        return [dict(kind="reftest", name=path.name, reference=ref, comparison="replaced-border-boxes",
                     boxes=boxes, expected=expected, surface=dict(replaced=subjects), replaced_controls=controls)]
    except (ValueError, KeyError, TypeError):
        return []
