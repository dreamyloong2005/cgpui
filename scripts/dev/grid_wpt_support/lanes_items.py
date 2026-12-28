"""Reviewed single-axis testharness helpers for Grid Lanes item contributions."""
from hashlib import sha256
import re

from . import definition_minima, definition_tracks, harness_item_sizes
from .definition_sources import HELPER
from .parsing_cases import unsupported

NAMES = re.compile(r"grid-lanes/items/(column|row)-(automatic-minimum-for-auto|"
                   r"(?:flex-track-intrinsic|intrinsic-track)-sizes|minimum-contribution-with-percentages)\.html")


class Minima(definition_minima.Minima):
    def handle_starttag(self, tag, attrs):
        # The shared stylesheet is one directory farther up from grid-lanes/items.
        if tag == "link" and dict(attrs).get("href") == "/css/support/grid.css":
            if dict(attrs).get("rel") != "stylesheet":
                raise ValueError("expected the Grid support stylesheet")
            self.add_rules((self.path.parents[3] / "support/grid.css").read_text(encoding="utf-8"))
            return
        super().handle_starttag(tag, attrs)


class Tracks(definition_tracks.Tracks):
    def handle_starttag(self, tag, attrs):
        src = dict(attrs).get("src")
        if tag == "script" and src == "../../grid-definition/support/testing-utils.js":
            if len(attrs) != 1 or sha256((self.path.parent / src).read_bytes()).hexdigest() != HELPER:
                raise ValueError("unrecognized lanes testing-utils.js")
            self.helper = True
            return
        super().handle_starttag(tag, attrs)


def cases(path, name):
    match = NAMES.fullmatch(name)
    if not match:
        return []
    lane, kind = match.groups()
    try:
        if kind == "automatic-minimum-for-auto":
            probes = definition_minima.minima(path, source_type=Minima, display="grid-lanes")
        elif kind == "minimum-contribution-with-percentages":
            probes = harness_item_sizes.extract(path, lane=lane)
        else:
            probes = definition_tracks.extract(Tracks(path), lane=lane)
        result = list(probes)
        for row in result:
            if row["kind"] == "unsupported":
                continue
            if row["property"] != f"grid-template-{lane}s":
                raise ValueError("unexpected read on the stacking axis")
            if "display:grid-lanes" not in row["declarations"].split(";"):
                raise ValueError("expected a grid-lanes container")
            row["context"] = dict(row["context"], grid_profile=1, lane_items=1, lane_rows=lane == "row")
        return result or [unsupported(1, "missing Grid Lanes item checks")]
    except (ValueError, KeyError, TypeError, IndexError, OSError) as exc:
        return [unsupported(1, f"unrecognized Grid Lanes item probe: {exc}")]
