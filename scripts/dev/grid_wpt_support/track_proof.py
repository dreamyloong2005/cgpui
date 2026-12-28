"""Verify §7.2.6 conflicts using the two independently replayed WPT programs."""
import re

from . import definition_replay
from .parsing_cases import TRACKS


def _replayed(index, case, expected):
    first = case["id"] - TRACKS.index(case["property"])
    group = index.get(first, {})
    return (group.get("file") == case["file"] and group.get("line") == case["line"]
            and group.get("definition_replay") == expected and not group.get("error")
            and group.get("definition_check_ids") == [first, first + 1]
            and all(index.get(first + n, {}).get("property") == prop for n, prop in enumerate(TRACKS)))


def verify(grid, checks):
    # conflicts_with is added after _source hashes, helper verification,
    # playback and _snapshot comparison. It alone is not proof: both
    # getter values could be wrong, or disagree with each other.
    index = {c["id"]: c for c in checks}
    evidence = {}
    for c in checks:
        peer = c.get("conflicts_with")
        if (not peer or c["status"] != "failed" or c.get("error") or c["kind"] != "resolved"
                or c["property"] not in TRACKS or not c["file"].endswith(".tentative.html")
                or c["file"].removeprefix("grid-definition/") not in definition_replay.PIN):
            continue
        a = index.get(peer["id"])
        if (not a or a["file"] != c["file"].replace(".tentative.", ".")
                or a["status"] != "passed" or a.get("error") or a["kind"] != "assigned"
                or peer != {key: a[key] for key in ("id", "file", "line", "expected")}
                or c.get("paired_track_read") != {"id": a["id"], "consistent": True}
                or a.get("track_inputs") != c["track_inputs"] or a["property"] != c["property"]
                or not _replayed(index, a, "passed") or not _replayed(index, c, "failed")
                or definition_replay._snapshot(a) != definition_replay._snapshot(c)):
            continue
        value = c.get("actual")
        if (not value or value != a.get("actual") or value not in a["expected"]
                or not set(a["expected"]).isdisjoint(c["expected"])
                or not re.fullmatch(r"\d+px(?: \d+px)*", value)):
            continue
        # For these simple fixtures the extra tracks are appended. Confirm
        # the rejected proposal is *exactly* omission of the implicit suffix.
        explicit = c["track_inputs"][1 + TRACKS.index(c["property"])]
        prefix = explicit.split()
        tracks = value.split()
        if (len(tracks) <= len(prefix) or tracks[:len(prefix)] != prefix
                or c["expected"] != [explicit or "none"]):
            continue
        evidence[c["id"]] = dict(
            rule="resolved-list-includes-implicit-tracks",
            spec="https://www.w3.org/TR/css-grid-2/#resolved-track-list",
            property=c["property"], peer=peer, native_value=value,
            explicit_count=len(prefix), implicit_count=len(tracks) - len(prefix),
            tentative_expected=c["expected"])
    return evidence
