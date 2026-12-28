"""Prove only the Grid Lanes counterparts of the overflowing vertical-rl group.

The measured Lanes host and live Grid layout must agree on every grid-axis
coordinate. Verify the pinned originals and the controls on *both* hosts;
the strict outcomes and the Level 1/2 proof dictionary are read-only.
"""
from hashlib import sha256

from . import baseline_safety_proof as ordinary

PAIR = {flow: f"grid-lanes/items/column-minimum-contribution-baseline-shim-vertical-{flow}.html"
        for flow in ("lr", "rl")}
PIN = {
    "lr": "1ea9805ad89c51c8229841add079ba95062e07dcb4b190afd6e19d4229d514cc",
    "rl": "091c1332cb39892aabc597848383bb84f163d548ad0d827d5ac071fbc215d505",
}


def _sources(grid):
    # Both pairs load the same check-layout and testharness helpers.
    peers = ordinary._sources(grid)
    if not peers:
        return None
    lanes = {}
    try:
        for flow, name in PAIR.items():
            path = grid / name
            if path.is_symlink() or sha256(data := path.read_bytes()).hexdigest() != PIN[flow]:
                return None
            lanes[flow] = data.decode().splitlines()
    except (OSError, UnicodeError):
        return None
    return lanes, peers


def _lane(flow, width, direction=None, first=25):
    # The generated inline blocks have the same width and x-baselines.
    # Stacking the two 50px blocks replaces two fixed 50px Grid rows.
    # An absolute box spans the lane, but the stacking CB is 0px high.
    query, boxes, edges, model = ordinary._model(flow, width, direction, first)
    query["context"] = dict(width=boxes[2], height=0, lane_baselines=True, grid_profile=1, lane_rows=False)
    column = f"{width}px" if direction else ordinary._track(width)
    css = f"display:grid-lanes;grid-template-columns:{column};justify-items:baseline"
    query["declarations"] = css + (";direction:"+direction if direction else "")
    for child in query["children"][:2]:
        child["line_height"] = 50
    if flow == "lr":
        query["children"][2]["declarations"] = "grid-column-start:1;grid-column-end:2"
    boxes[-1] = 0
    return query, boxes, edges, model


def _panel(lines, flow, i, peer, probe):
    line = (56 if flow == "lr" else 57) + 6*i
    column = ordinary._track(ordinary.MAXIMA[i])
    title = f'<div class="grid-lanes" style="grid-template-columns: {column};">'
    if len(lines) < line+3 or lines[line-1] != title:
        return None
    # Only the ordinary Grid fixture asserts the abspos box's height.
    # No ordinal or message before that final assertion can be dropped.
    if peer["checks"][-1]["key"] != "height" or peer["check_layout"][-1] != "passed":
        return None
    checks = [dict(c, line=line+c["index"]) for c in peer["checks"][:-1]]
    differences = [dict(c, line=line+c["index"]) for c in peer["differences"]]
    for index, name in enumerate(("item1", "item2", "area"), 1):
        attrs = " ".join(f'{c["attribute"]}="{c["authored"]}"' for c in checks if c["index"] == index)
        if lines[line+index-1].strip() != f'<div class="{name}" {attrs}></div>':
            return None
    query, boxes, edges, _ = probe
    return dict(query, file=PAIR[flow], line=line, expected=[], actual=boxes, used_edges=edges, checks=checks,
                differences=differences, check_layout=peer["check_layout"][:-1], status=peer["status"],
                **({"wpt_messages": peer["wpt_messages"]} if differences else {}))


def _variants():
    for flow in PAIR:
        for direction in ("ltr", "rtl"):
            for width, first in ((88, 25), (120, 25), (88, 5)):
                probe = _lane(flow, width, direction, first)
                model = probe[3]
                yield probe, dict(writing_mode="vertical-"+flow, direction=direction, track=width,
                                  group=model["group_width"], x=model["safe_x"])


def _linked(proof, peers, i, model, controls):
    # The Level 1/2 proof must already attest this exact track, its
    # successful controls and all independent direction/size variations.
    align = ordinary.ALIGN
    expected = dict(model, rule="baseline-group-safe-overflow", spec=align+"align-by-baseline",
                    fallback=align+"baseline-values", safety=align+"overflow-values",
                    start=align+"valdef-self-position-flex-start", margins=align+"baseline-self-alignment",
                    sizing="https://www.w3.org/TR/css-grid-2/#algo-baseline-shims",
                    source_sha256=ordinary.PIN["css/css-grid/"+ordinary.PAIR["rl"]],
                    column=ordinary._track(ordinary.MAXIMA[i]), mirrored_control=peers[i]["id"],
                    matching_width_control=peers[9]["id"], native_controls=controls)
    return ordinary._exact(proof, expected)


def verify(grid, checks, proofs):
    if not isinstance(proofs, dict) or not proofs:
        return {}
    if any(not isinstance(c, dict) or type(c.get("id")) is not int or c["id"] < 0 for c in checks):
        return {}
    lanes = [c for c in checks if c.get("file") in PAIR.values()]
    peers = [c for c in checks if c.get("file") in ordinary.PAIR.values()]
    if len(lanes) != 12 or len(peers) != 12 or len({c["id"] for c in checks}) != len(checks):
        return {}
    sources = _sources(grid)
    if not sources:
        return {}
    local, regular = sources
    variants, controls = map(list, zip(*_variants()))
    evidence, probes = {}, []
    for flow in PAIR:
        for i, cap in enumerate(ordinary.MAXIMA):
            n = len(probes)
            peer = ordinary._panel(regular[flow], flow, i)
            if not peer or not ordinary._exact(peers[n], dict(peer, id=peers[0]["id"]+n)):
                return {}
            probe = _lane(flow, cap)
            panel = _panel(local[flow], flow, i, peer, probe)
            if not panel or not ordinary._exact(lanes[n], dict(panel, id=lanes[0]["id"]+n)):
                return {}
            probes.append(probe)
            if panel["status"] != "failed":
                continue
            linked = peers[n]["id"]
            model = probe[3]
            if flow != "rl" or not _linked(proofs.get(linked), peers, i, model, controls):
                return {}
            evidence[lanes[n]["id"]] = dict(
                model, rule="lane-baseline-group-safe-overflow", source_sha256=PIN[flow],
                column=ordinary._track(cap), ordinary_grid_control=linked,
                mirrored_control=lanes[i]["id"], matching_width_control=lanes[9]["id"],
                spec=ordinary.ALIGN+"align-by-baseline", fallback=ordinary.ALIGN+"baseline-values",
                safety=ordinary.ALIGN+"overflow-values", native_controls=controls)
    if len(evidence) != 3 or not ordinary._confirmed(probes+variants):
        return {}
    return evidence
