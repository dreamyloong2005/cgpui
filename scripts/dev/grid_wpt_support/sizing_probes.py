"""Generated testharness.js probes for indefinite Grid track sizing."""
from hashlib import sha256
import re

from .parsing_cases import case
from .parsing_fixtures import Fixture
from .parsing_literals import Literals

FIT = "layout-algorithm/grid-fit-content-percentage.html"
LANE_FIT = "grid-lanes/items/column-fit-content-percentage.html"
DIGESTS = {FIT: "cf4dab0450b3e454676a99caa346cc0f9eb4315f5dac015f85aba708c3cff1b3",
           LANE_FIT: "a089c7796bf0f6f38ad66bbf3815dc39ebd19a78c4c1d417ff7e1d16c3dcc2e6"}


def _fit(source, lane=False):
    [(line, code)] = source.scripts
    marker = code.index("[", code.index("const percentage of"))
    percentages = Literals(code[marker:], line).value(0)
    minimum, maximum = map(int, re.findall(r"const (?:min|max)Content = (\d+);", code))
    line += code[:code.index("assert_equals")].count("\n")
    # Two adjacent equal-width, left-floating blocks have no separating
    # whitespace. Their rows use the same native greedy wrap as Ahem runs.
    child = source.rules[".item::before"]
    width = float(child["width"][:-2])
    height = float(child["height"][:-2])
    container = float(source.rules[".container"]["width"][:-2])
    for auto in (False, True):
        item = dict(min_content=width, max_content=2 * width, word_0=width, word_1=width,
                    line_height=height)
        if not auto:
            item.update(min_width=0)
        for calc in (False, True):
            for pct in percentages:
                column = min(maximum, max(minimum if auto else 0, pct * maximum // 100))
                block = maximum if column < maximum else minimum
                value = f"calc(0px + {pct}%)" if calc else f"{pct}%"
                css = "grid-template-columns:fit-content(" + value + ")"
                context = dict(available_width=container)
                if lane:
                    context.update(grid_profile=1, lane_items=1, lane_fit=1)
                    css = "display:inline grid-lanes;" + css
                else:
                    css = "display:inline-grid;" + css
                data = dict(children=[item], context=context)
                checks = [dict(index=i, mode="offset", key=key, value=expected)
                          for i, key, expected in ((1, "width", column), (1, "height", block),
                                                   (0, "width", maximum), (0, "height", block))]
                yield case(line, "geometry", css, checks=checks, **data)
                yield case(line + 4, "resolved", css, "grid-template-columns", f"{column}px", **data)


def cases(path, name):
    if sha256(path.read_bytes()).hexdigest() != DIGESTS[name]:
        raise ValueError("unreviewed Grid sizing probe")
    return list(_fit(Fixture(path), name == LANE_FIT))
