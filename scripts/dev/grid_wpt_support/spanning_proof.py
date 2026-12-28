"""Cross-check §12.5.1 with resolved reads and paired native control streams."""
from hashlib import sha256

from . import evaluate, grid_panels, protocol, spanning_distribution as distribution

COLUMNS = "grid-definition/grid-template-columns-fit-content-001.html"
ROWS = "grid-definition/grid-template-rows-fit-content-001.html"
MINMAX = "layout-algorithm/grid-minmax-spanning-items-columns-001.html"
PIN = {
    COLUMNS: "cd63d876ab430c99c11f524c5e63df9f7df63b3d664a4b74187ae93843e9ddcb",
    ROWS: "50538462e9cdc780a6ef6126cbace8a548d6c0ffed8d6307a39197f470e34568",
    MINMAX: "49857512716e629c1fa73331f6a4366b2a5f93753c9a769d134254ac68e0fb6d",
    COLUMNS.replace(".html", "-ref.html"): "0a1b3952e7792276c62270591ef08cd4bb691624399951d38ee6c2068c3c1742",
    ROWS.replace(".html", "-ref.html"): "6868126fb846659da94ae5b5a620cd1e4a04d0b8e7e9f9bdb4e68b73ddb76cee",
}
SPEC = "https://www.w3.org/TR/2025/CRD-css-grid-2-20250326/#extra-space"


def _reviewed(grid, name):
    path = grid / name
    return path.is_file() and sha256(path.read_bytes()).hexdigest() == PIN[name]


def _px(tracks):
    return " ".join(f"{value:g}px" for value in tracks)


def _controls(grid, case):
    name = case["file"]
    if not _reviewed(grid, name) or case["expected"] or "reason" in case or "replay_disagreement" in case:
        raise ValueError("not a reviewed sizing comparison")
    if name == MINMAX:
        if case["kind"] != "geometry" or "reference_case" in case or "error" in case:
            raise ValueError("not an uncontested geometry trace")
        prop, template, specified, legacy = distribution.minmax(case)
    else:
        ref = name.replace(".html", "-ref.html")
        if case["kind"] != "reftest" or case["reference"] != ref or not _reviewed(grid, ref):
            raise ValueError("not a reviewed panel comparison")
        prop, template, specified, legacy = distribution.panel(case, name == ROWS)

    def fixed(tracks):
        return dict(case, declarations=case["declarations"].replace(template, _px(tracks)))
    previous = fixed(legacy)
    if name != MINMAX:
        # Match the entire reference input (children and context included).
        if protocol.request(0, previous) != protocol.request(0, case["reference_case"]):
            raise ValueError("reference differs in more than the pre-2023 track list")
        previous = case["reference_case"]
    queries = [dict(case, kind="resolved", property=prop), case, fixed(specified), previous]
    return queries, (prop, specified, legacy)


def _geometry(case, previous, specified, legacy):
    count = len(case["children"])
    old = evaluate.compare(case, previous, [])
    if (case["actual"] != distribution.rectangles(specified, count) or
            old["actual"] != distribution.rectangles(legacy, count) or old["status"] != "passed" or
            any(old["used_edges"]) or any(case["used_edges"])):
        return False
    # Each child has exactly two original checkLayout attributes. Check
    # trace completeness and require every failing ordinal to be explained.
    statuses, missed = [], []
    for index in range(1, count + 1):
        for offset, key in enumerate(("width", "height"), 2):
            n = len(statuses)
            check = case["checks"][n]
            value = old["actual"][index*4 + offset]
            if (check["key"] != key or check["index"] != index or check["mode"] != "offset"
                    or check["attribute"] != "data-expected-" + key or check["adjust"] != 0
                    or check["value"] != value or check["authored"] != f"{value:g}"):
                return False
            changed = value != case["actual"][index*4 + offset]
            if changed:
                missed.append(n)
            statuses.append("failed" if changed else "passed")
    return (bool(missed) and len(case["checks"]) == len(statuses) and statuses == case["check_layout"]
            and missed == [d["ordinal"] for d in case["differences"]]
            and missed == [n for n, message in case["wpt_messages"] if message])


def _proof(case, tracks, answers):
    prop, specified, legacy = tracks
    read, native, control, previous = answers
    if (read != ("ok", _px(specified)) or native[0] != "ok" or native != control
            or previous[0] != "ok" or previous == native):
        return None
    geometry = case["kind"] == "geometry"
    # Reproduce the actual strict failure, not merely another mismatch
    # at the same location. In particular, a backend error is not evidence.
    replay = evaluate.compare(case, native, [] if geometry else [previous])
    if (replay["status"] != "failed" or replay.get("error") != case.get("error")
            or any(case.get(key) != value for key, value in replay.items())):
        return None
    if geometry:
        if not _geometry(case, previous, specified, legacy):
            return None
    elif (grid_panels._read(native[1]) != distribution.paint(case, specified, case["file"] == ROWS)
          or grid_panels._read(previous[1]) != distribution.paint(case, legacy, case["file"] == ROWS)):
        return None
    elif "error" in replay:
        if (replay["error"] != "different panel geometry" or "actual" in case
                or replay["frame"][:2] == replay["expected_frame"][:2]):
            return None
    elif replay.get("differing_pixels", 0) <= 0:
        return None
    return dict(rule="non-affected-track-distribution", spec=SPEC, property=prop,
                note="docs/grid-spanning-contributions.md", resolved=read[1],
                specified=_px(specified), pre_2023=_px(legacy),
                comparison="identical complete native " + ("boxes and edges" if geometry else "frame and paint"),
                matching_stream_sha256=sha256(native[1].encode()).hexdigest())


def verify(grid, checks):
    """Only report reproduced discrepancies. Never edit original cases or their results."""
    work, queries = [], []
    for case in checks:
        if case.get("status") != "failed" or case.get("file") not in (ROWS, COLUMNS, MINMAX):
            continue
        try:
            probes, tracks = _controls(grid, case)
        except (KeyError, ValueError, TypeError, IndexError):
            continue
        work.append((case, tracks))
        queries.extend(probes)
    if not work:
        return {}
    results = protocol.run(queries)
    if len(results) != len(queries):
        return {}
    proofs = {}
    for i, (case, tracks) in enumerate(work):
        try:
            if evidence := _proof(case, tracks, results[i*4:i*4+4]):
                proofs[case["id"]] = evidence
        except (KeyError, ValueError, TypeError, IndexError):
            continue
    return proofs
