"""Pinned Flex CSS and animation WPT adapters; do not evaluate untrusted JS."""
from pathlib import Path

from grid_wpt_support.parsing_fixtures import Fixture
from .css_animation import animation
from .css_computed import computed, inheritance
from .css_parsing import parsing
from .css_records import unsupported
from .css_first_letter import first_letter


def handles(path: Path):
    path = Path(path)
    if path.parent.name in {"parsing", "getcomputedstyle", "animation"}:
        return True
    if path.parent.name == "balance":
        return path.stem.startswith(("flex-flow-", "flex-wrap-", "flex-line-count-")) and (
            path.stem.endswith(("-valid", "-invalid", "-computed", "-shorthand")))
    return path.name in {"flex-shorthand-calc.html", "inheritance.html", "flexbox_first-letter.html"}


def compare(case, actual):
    ok = actual == case["expected"]
    if case.get("negate"):
        ok = actual.startswith("ok:") and len(actual) > 3 and not ok
    return dict(status="passed" if ok else "failed", actual=actual)


def collect(path: Path):
    path = Path(path)
    fixture = Fixture(path)
    handler = {"getcomputedstyle": computed, "animation": animation}.get(path.parent.name, parsing)
    if path.name == "inheritance.html":
        handler = inheritance
    if path.name == "flexbox_first-letter.html":
        handler = first_letter
    records = []
    for line, source in fixture.scripts:
        if not source.strip():
            continue
        try:
            rows = list(handler(fixture, line, source))
            records.extend(rows or [unsupported(line, "no translated assertions in CSS script")])
        except (TypeError, IndexError, KeyError, ValueError, AttributeError, OSError) as exc:
            records.append(unsupported(line, f"{handler.__name__}: {exc}"))
    return records or [unsupported(1, "no CSS assertion program")]
