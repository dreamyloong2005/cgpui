"""First/last baseline sharing against decorated in-flow block references."""
import re

from . import diagram, grid_panels, pixels, protocol, reference, sampling


def _decoration(doc):
    css = doc["css"] + "\n" + "\n".join(n["attrs"].get("style", "") for n in doc["nodes"])
    rest, count = re.subn(r"\btext-decoration\s*:\s*underline\s+blue\s*;", "", css)
    if count != 1 or re.search(r"text-decoration|text-underline|\\", rest, re.I):
        raise ValueError("unexpected text decoration cascade")


def _metrics(style):
    em = reference.length(style.get("font-size", "16px"))
    if (style.get("font-family") != "Ahem" or em != reference.length(style.get("line-height", "0px")) or
            not 0 < em <= 512 or em % 1):
        raise ValueError("expected integer square Ahem")
    return em


def _run(node, style, em):
    if node["text"] not in ("A\xa0", "\xa0A") or style.keys() & {"writing-mode", "direction"}:
        raise ValueError("expected one nonbreaking Ahem pair")
    box = dict(leading_nbsp=node["text"].startswith("\xa0"), baseline_run_em=_metrics(style),
               underline_em=em, underline_r=0, underline_g=0, underline_b=255)
    color = reference.color(style.get("color", "rgb(0, 0, 0)"))
    if not color:
        raise ValueError("expected opaque Ahem")
    diagram.put_color(box, "glyph", color)
    return box


def _block(nodes, css, em):
    tags = [n["tag"] for n in nodes[3:]]
    zi, xi = (3, 4) if tags == ["z", "x"] else (4, 3)
    z, x = css[zi], css[xi]
    common = reference.TEXT | {"min-width", "min-height", "background-color"}
    if (sorted(tags) != ["x", "z"] or nodes[zi]["text"] or
            z.keys()-common-{"width", "height"} or x.keys()-common-{"margin-left"} or
            "display" in css[2] or any(s.get("display", "block") != "block" for s in (z, x))):
        raise ValueError("unexpected baseline control stack")
    run = _run(nodes[xi], x, em)
    h = reference.length(z.get("height", "0px"))
    w = reference.length(z.get("width", "0px"))
    if (min(w, h) <= 0 or w < reference.length(z.get("min-width", "0px")) or
            h < reference.length(z.get("min-height", "0px")) or
            2*run["baseline_run_em"] < reference.length(x.get("min-width", "0px")) or
            run["baseline_run_em"] < reference.length(x.get("min-height", "0px"))):
        raise ValueError("unsupported baseline control minimum")
    for name, s in (("empty", z), ("run", x)):
        ink = reference.color(s.get("background-color", "transparent"))
        if not ink:
            raise ValueError("missing block background")
        diagram.put_color(run, name, ink)
    return run | dict(empty_width=w, empty_height=h, empty_after=zi > xi,
                      run_margin=reference.length(x.get("margin-left", "0px")))


def _panel(nodes, css, control):
    if ([n["parent"] for n in nodes] != [-1, 0, 0, 2, 2] or
            [n["tag"] for n in nodes[:3]] != ["div", "y", "div"] or
            any(nodes[i]["text"].strip(reference.SPACE) for i in (0, 2)) or
            css[0].get("text-decoration-line") != "underline" or
            any(s.keys() & {"position", "direction", "vertical-align"} for s in css)):
        raise ValueError("unexpected baseline diagram")
    em = _metrics(css[0])
    end = 3 if control else 5
    styles = [dict(s) for s in css[:end]]
    del styles[0]["text-decoration-line"]
    row = diagram.request([dict(n, text="") for n in nodes[:end]], styles, 0, flush=True)
    y, main = row["children"]
    y.update(_run(nodes[1], css[1], em))
    if control:
        main.update(_block(nodes, css, em))
    else:
        if (css[2].get("display") != "grid" or
                any(n["tag"] != "x" for n in nodes[3:])):
            raise ValueError("missing baseline sharing subgrid")
        index, = [j for j in (3, 4) if nodes[j]["text"]]
        main["children"][index-3].update(_run(nodes[index], css[index], em))
    return row | dict(property="grid-panel")


def requests(doc, ref, test_panels, control_panels, name):
    _decoration(doc)
    _decoration(ref)
    rows = []
    for a, b in zip(test_panels, control_panels, strict=True):
        row, target = _panel(*a, False), _panel(*b, True)
        if protocol.request(0, row) == protocol.request(0, target):
            raise ValueError("indistinguishable baseline controls")
        rows.append(row | dict(reference=name, reference_case=target, subgrid_baseline=True,
                               panel_index=len(rows)))
    return rows


def _coverage(rects):
    # As in baseline_diagrams, test fifth-em Ahem offsets at 10x. The
    # square root stroke is integral; no fractional stroke is sampled.
    if (sum(r[4:] == [0, 0, 255] for r in rects) != 2 or
            any(not (0 <= x < x+w <= 800 and 0 <= y < y+h <= 600) for x, y, w, h, *_ in rects) or
            any(v % 1 for r in rects[:4] for v in r[:4])):
        raise ValueError("missing underlines, clipped paint or fractional grid stroke")
    return sampling.sample([[x*10, y*10, w*10, h*10, *rgb] for x, y, w, h, *rgb in rects])


def compare(value, references):
    try:
        if len(references) != 1 or references[0][0] != "ok":
            raise ValueError("missing independent baseline reference")
        frame, paint = grid_panels._read(value)
        expected, control = grid_panels._read(references[0][1])
        if frame[:2] != expected[:2] or len(paint) != len(control):
            raise ValueError("different block advances or paint counts")
        result = pixels.compare(_coverage(paint), _coverage(control), 8000, 6000)
        return result | dict(comparison_scale=10, frame=frame, expected_frame=expected,
                             actual=paint, expected_rectangles=control)
    except ValueError as error:
        return dict(status="failed", error=str(error))
