"""Classify every selected source. No silent fallback to browser geometry."""
import subprocess
from . import anonymous, printing, flow_stack, flow_scroll, flow_overflow, panel_ink, diagram_ink
from . import balance, crash, css_cases, flows, gap, geometry, position, protocol, reference, reference_visual, square


def collect(folder, selected, browser):
    checks = []
    def record(name, cases):
        for case in cases:
            status = "unsupported" if case["kind"] == "unsupported" else "not-run"
            case.update(file=name, id=len(checks), status=status)
            checks.append(case)
    sources = [name for name, row in selected.items()
               if row["type"] == "testharness" and not css_cases.handles(folder / name)
               and not name.startswith("balance/")]
    layouts = geometry.collect(folder, sources, browser)
    diagrams = {}
    for name, row in selected.items():
        path = folder / name
        if len(row["urls"]) != 1:
            cases = [dict(kind="unsupported", reason="URL variants require separate execution")]
        elif css_cases.handles(path):
            cases = css_cases.collect(path)
        elif name.startswith("balance/"):
            cases = balance.collect(path, row)
        elif row["type"] == "crashtest":
            cases = crash.collect(path, row)
        elif row["type"] == "print-reftest":
            cases = printing.collect(path, row)
        elif name in layouts:
            cases = layouts[name]
        elif row["type"] in ("manual", "visual"):
            cases = reference_visual.collect(path, row, browser)
        elif row["type"] == "reftest":
            cases = flow_stack.collect(path, row, browser) or flow_scroll.collect(path, row, browser)
            cases = cases or flow_overflow.collect(path, row, browser)
            if not cases and name.startswith("gap-"):
                cases = gap.collect(path, row, browser)
            cases = cases or anonymous.collect(path, row)
            cases = cases or position.collect(path, row) or reference.collect(path, row, browser)
            if not cases:
                cases = flows.collect(path, row, browser)
            if not cases and square.supports(row):
                diagrams[name] = row
                continue
        else:
            cases = []
        if not cases:
            row.update(status="unadapted", reason=f"no native {row['type']} adapter")
        record(name, cases)
    for name, cases in square.collect(folder, diagrams, browser).items():
        record(name, cases)
    return checks


def compare(case, results):
    if not results:
        raise ValueError("empty native assertion")
    for status, value in results:
        if status != "ok":
            return dict(status="failed", native_error=True, reason=value)
    if case.get("paint_position"):
        return position.compare_paint(case, results)
    if case.get("paint_flows"):
        from . import flows_ink
        return flows_ink.compare(case, results)
    if case.get("diagram"):
        return diagram_ink.compare(case, results)
    if case["kind"] == "runs":
        from . import anonymous_ink
        return anonymous_ink.compare(case, results[0][1])
    if case["kind"] in ("paint", "stack"):
        painter = flow_stack if case["kind"] == "stack" else square
        return painter.compare(case, [value for _, value in results])
    if case["kind"] == "print":
        return printing.compare(case, results[0][1])
    if case["kind"] in ("scroll", "hit"):
        from . import geometry_scroll, geometry_hit
        if case["kind"] == "hit":
            return geometry_hit.compare(case, results[0][1])
        return geometry_scroll.compare(case, [value for _, value in results])
    if case["kind"] == "css":
        return css_cases.compare(case, results[0][1])
    if case["kind"] == "crash":
        return crash.compare(case, [value for _, value in results])
    if case.get("surface"):
        if case.get("comparison", "").startswith("scroll-"):
            return panel_ink.compare(case, results, flow_scroll.compare)
        return panel_ink.compare(case, results, reference.compare if case["kind"] == "reftest" else flows.compare)
    frames = [protocol.rectangles(box, v) for box, (_, v) in zip(case["boxes"], results, strict=True)]
    if case["kind"] == "visual":
        return reference_visual.observe(case, frames)
    if case["kind"] == "gap":
        return gap.compare(case, frames)
    if case["kind"] == "flows":
        return flow_scroll.compare(case, frames) if case["comparison"].startswith("scroll-") else flows.compare(case, frames)
    simple = {"position": position, "geometry": geometry, "square": square, "reftest": reference}
    if case["kind"] in simple:
        return simple[case["kind"]].compare(case, frames)
    if case["kind"] == "balance":
        return balance.compare(case, frames)
    raise ValueError("unregistered comparer: " + case["kind"])

def evaluate(checks):
    lines = []
    offsets = []
    for case in checks:
        if case["status"] != "not-run":
            continue
        try:
            batch = protocol.requests(case)
            if not batch:
                raise ValueError("empty request batch")
            offsets.append((case, slice(len(lines), len(lines) + len(batch))))
            lines.extend(batch)
        except (KeyError, ValueError, TypeError) as exc:
            case.update(status="failed", reason=str(exc))
    if not lines:
        return
    try:
        answers = protocol.run(lines)
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        for case, _ in offsets:
            case.update(status="not-run", reason=f"native transport: {exc}")
        return
    for case, span in offsets:
        try:
            result = compare(case, answers[span])
            if result.get("status") not in ("failed", "passed", "unsupported"):
                raise ValueError("comparer missing verdict")
            case.update(result)
        except (KeyError, IndexError, ValueError, TypeError) as exc:
            case.update(status="failed", reason=str(exc))
