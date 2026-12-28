"""Replay original Grid Lanes accessor programs over the native output stream."""
from collections import defaultdict
from hashlib import sha256
import json
import math

from . import cssom_replay, inventory, lanes_subgrid, wpt_replay
from .lanes_probes import Document

REPEAT = "grid-lanes/track-sizing/auto-repeat/"
# All 18 reviewed auto-repeat programs including their relative filenames.
DIGEST = "14fc490868ef785770fb2eec9438a38744b2ed381bc7b4ea54d34169b289b6bf"


def _repeat_sources(grid):
    names = (f.relative_to(grid).as_posix() for f in (grid / REPEAT).rglob("*.html"))
    files = inventory.inventory(grid, names)
    programs = {name: Document(grid / name, grid).program for name, row in files.items()
                if row["type"] == "testharness"}
    if sha256(json.dumps(programs, sort_keys=True).encode()).hexdigest() != DIGEST:
        raise ValueError("untrusted or incomplete lane auto-repeat programs")
    return programs


def compare_ratio(case, value):
    try:
        width, height = map(float, value.split())
    except ValueError:
        return dict(status="failed", error="missing native lane image dimensions")
    if not (math.isfinite(width) and math.isfinite(height) and width >= 0 and height > 0):
        return dict(status="failed", error="invalid lane image dimensions")
    ratio = width / height
    if not math.isfinite(ratio):
        return dict(status="failed", error="nonfinite lane image ratio")
    matched = any(ratio == int(n) for n in case["expected"])
    return dict(status="passed" if matched else "failed", actual=str(ratio),
                lane_rect=[width, height])


def _row(case):
    prop = case["property"]
    value = case["actual"]
    if prop == "rect-ratio":
        value = case["lane_rect"]
    elif prop == "offsetWidth":
        if not value.isdecimal():
            raise ValueError("noninteger offsetWidth")
        value = int(value)
    return [case["lane_read"], prop, value]


def verify(grid, checks, browser):
    groups = defaultdict(list)
    for c in checks:
        if "lane_read" in c:
            groups[c["file"]].append(c)
        elif c.get("context", {}).get("lane_probe"):
            raise ValueError("missing target for lane accessor")
    sources = {}
    if any(n.startswith(REPEAT) for n in groups):
        sources.update(_repeat_sources(grid))
    if any(n.startswith(lanes_subgrid.FOLDER) for n in groups):
        sources.update({lanes_subgrid.FOLDER + k: v for k, v in lanes_subgrid._sources(grid).items()})
    programs, rows, active = [], [], []
    for name, group in groups.items():
        if not browser or any("actual" not in c for c in group):
            for c in group:
                if c["status"] == "passed":
                    c.update(status="unsupported", reason="needs native lane getters and Chromium")
            continue
        if name not in sources:
            raise ValueError("unreviewed lane getter program")
        programs.append("(document, window, getComputedStyle, test) => {\n" + sources[name] + "\n}")
        rows.append([_row(c) for c in group])
        active.extend(group)
    if active:
        helpers = [wpt_replay._script(grid.parents[1] / "resources", "testharness.js"),
                   "const programs = [" + ",\n".join(programs) + "];"]
        page = wpt_replay.document(helpers, rows, "lanes_subgrid_host.js")
        cssom_replay.reconcile(active, wpt_replay.execute(page, browser))
