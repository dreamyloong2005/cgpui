"""Read the UA's default font family and em, not its glyph or box metrics."""
from functools import lru_cache

from grid_wpt_support.cascade import computed_styles
from .geometry_text import text_fields
from .position_style import px


@lru_cache(maxsize=4)
def defaults(browser):
    if browser is None:
        raise ValueError("needs Chromium for default font cascade")
    node = dict(parent=-1, tag="span", attrs={}, text="x")
    fixture = dict(css="span { padding-left: 1em; }", nodes=[node], selector="*", check_wrapper=True)
    [[style]] = computed_styles([fixture], browser)
    return node["default_family"], px(style["padding-left"])


def label(text, css, browser):
    family, em = defaults(browser)
    font = {k: v for k, v in css.items() if k in ("font-family", "line-height")}
    return text_fields(dict(text=text, default_family=family), {"font-size": f"{em}px", **font})
