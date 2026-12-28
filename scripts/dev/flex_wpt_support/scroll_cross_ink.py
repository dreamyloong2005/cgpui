"""Exercise the absolute red underlay and the physical scrollport of every strip."""
from .flow_scroll_boxes import CLASSIC
from .panel_colors import color
from .position_style import px


def brushes(panel, pseudo):
    css = panel["style"]
    side = "right" if css.get("overflow-y") == "scroll" else "bottom"
    width, rule, rgb = css["border-" + side].split()
    if rule != "solid" or pseudo["inset"] != "0" or pseudo["position"] != "absolute":
        raise ValueError("unsupported cross-axis decoration")
    return [dict(fill=color(css["background-color"]), edges={side: [px(width), color(rgb)]},
                 clip=True, placement=2),
            dict(fill=color(pseudo["background-color"]), edges={}, clip=False,
                 level=int(pseudo["z-index"]), placement=1, inset=True),
            *(dict(fill=color(child["style"]["background-color"]), edges={}, clip=False)
              for child in panel["children"])]


def stripes(control):
    vertical = control["style"].get("writing-mode") == "vertical-lr"
    cursor = 0
    draws = []
    for child in control["children"]:
        s = child["style"]
        if vertical:
            width, height = px(s.get("width", f"{CLASSIC}px")), px(control["style"]["height"])
            box = [cursor, 0, width, height]
            cursor += width
        else:
            width, height = px(s["width"]), px(s.get("height", f"{CLASSIC}px"))
            box = [0, cursor, width, height]
            cursor += height
        draws.append([*box, color(s["background-color"])])
    return dict(stripes=draws)


def remove_underlay(box, frames, draws):
    # The original geometry comparison below still receives only the five
    # normal-flow children. Check the pseudo's layout AND clipped paint here.
    w, h = frames[0][2:]
    port = [0, 0, w-box.get("gutter_x", 0)-box.get("border_right", 0),
            h-box.get("gutter_y", 0)-box.get("border_bottom", 0)]
    if frames[1] != port or len(draws) < 3 or draws[2] != port + [0xff0000]:
        raise ValueError("missing or incorrectly clipped red underlay")
    return frames[:1] + frames[2:]
