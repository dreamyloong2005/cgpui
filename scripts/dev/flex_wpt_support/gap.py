"""Independent reference controls for gap reftests, not browser Flex geometry."""
from math import isfinite
import re

from .gap_blocks import blocks, paint
from .gap_reference import expected
from .gap_sections import Section, pair
from .reference_pixels import raster
from .reference_source import Diagram

_SQUARES = {"/css/reference/ref-filled-green-100px-square.xht",
            "/css/reference/ref-filled-green-100px-square-only.html"}


class Blocks(Diagram):
    def handle_starttag(self, tag, attrs):
        super().handle_starttag(tag, attrs)
        if tag == "div":
            self.stack[-1]["tag"] = tag


def _caption(doc):
    text = "".join(doc.caption).strip()
    # A space before <strong> absorbs a redundant leading space in it.
    return text.replace(" <strong> ", " <strong>")


def _case(path, row, browser):
    url, = row["urls"]
    (ref, relation), = row["references"]
    if (url != "/css/css-flexbox/" + path.name or relation != "==" or
            any(v["metadata"] for v in row["variants"])):
        raise ValueError("unexpected URL, relation or metadata")
    collapse = path.name == "gap-collapse.html"
    section = re.fullmatch(r"gap-\d+-(ltr|rtl|rl|lr)\.html", path.name)
    references = {url[:-5] + "-ref.html"} if collapse or section else _SQUARES
    if ref not in references:
        raise ValueError("unexpected reference URL")
    reference = path.parents[2] / ref.lstrip("/")
    test = (Section if section else Blocks)(path, url)
    target = (Section if section else Blocks if collapse else Diagram)(reference, ref)
    if test.refs != row["references"] or target.refs or _caption(test) != _caption(target):
        raise ValueError("reference or caption mismatch")
    data = pair(test, target, browser) if section else blocks(test, target, collapse)
    return dict(kind="gap", name=path.name, reference=ref, **data)


def collect(path, row, browser=None):
    if row["type"] != "reftest" or not path.name.startswith("gap-"):
        return []
    try:
        return [_case(path, row, browser)]
    except (KeyError, ValueError, OSError, TypeError, IndexError) as exc:
        return [dict(kind="unsupported", name=path.name, reason=f"gap: {exc}")]


def compare_colors(actual, target):
    # Translate both surfaces together to retain external outline pixels.
    dx, dy = (-min([0] + [r[i] for r in actual + target]) for i in (0, 1))
    a, b = (raster([[x + dx, y + dy, w, h, fill] for x, y, w, h, fill in rects])
            for rects in (actual, target))
    count = 0 if a == b else sum(a[i:i+3] != b[i:i+3] for i in range(0, len(a), 3))
    return dict(status="failed" if count else "passed", differing_pixels=count, actual=actual)


def compare(case, results):
    try:
        if len(results) != len(case["boxes"]):
            raise ValueError("incomplete gap results")
        for frames in results:
            if not frames or frames[0][:2] != [0, 0] or any(
                    len(r) != 4 or not all(map(isfinite, r)) or min(r[2:]) < 0 for r in frames):
                raise ValueError("invalid gap rectangle")
        if case["comparison"] == "caption-relative-solid-rgb":
            return compare_colors(paint(case, results), case["expected"])
        if case["comparison"] != "margin-control-border-boxes":
            raise ValueError("invalid gap comparator")
        actual, *labels = results
        target = expected(case["expected"], labels)
        error = max(abs(a - b) for left, right in zip(actual, target, strict=True)
                    for a, b in zip(left, right, strict=True))
        return dict(status="passed" if error <= .001 else "failed", actual=actual,
                    control_frames=target, max_error=error)
    except (KeyError, IndexError, ValueError, TypeError, StopIteration, OverflowError) as exc:
        return dict(status="failed", actual=results, reason=str(exc))
