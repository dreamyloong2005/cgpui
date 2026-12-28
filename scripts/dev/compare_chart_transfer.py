#!/usr/bin/env python3
"""Interleave two trusted lab_charts_transfer binaries on one native desktop."""
import argparse
import json
import os
from pathlib import Path
import platform
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "ci"))
from windows_session import session

if __package__:
    from .chart_pairs import interleave
    from .chart_transfer_samples import MODES, SURFACES, compare, parse
else:
    from chart_pairs import interleave
    from chart_transfer_samples import MODES, SURFACES, compare, parse


def collect(baseline, candidate, count, backend, system, mode):
    if mode not in MODES:
        raise ValueError("unsupported mode")
    return with_session(backend, system, lambda run: interleave(
        baseline, candidate, count, lambda binary: run(binary, mode), compare))


def with_session(backend, system, measure):
    if (backend, system) not in SURFACES:
        raise ValueError("unsupported backend, system or mode")
    env = dict(os.environ, CGPUI_RENDERER=backend)
    if system in ("x11", "wayland"):
        env["CGPUI_LINUX_BACKEND"] = system
    initial = None
    samples = 0

    def check_session():
        nonlocal initial, samples
        if system != "win32":
            return
        current = session()
        if current["session"] != "unlocked" or current["remote"] or current["ac_line"] not in (0, 1):
            raise ValueError(f"need an unlocked local desktop and known power source: {current}")
        if initial is not None and initial != current:
            raise ValueError("power or session changed during transfer comparison")
        initial = current
        samples += 1

    def run(binary, mode):
        command = [str(binary), backend, system, mode]
        check_session()
        output = subprocess.check_output(command, env=env, encoding="utf-8", timeout=60)
        check_session()
        return parse(output, backend, system, mode)

    result = measure(run)
    if initial is not None:
        result["win32_session"] = dict(initial, samples=samples)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("backend", choices=sorted({backend for backend, _ in SURFACES}))
    parser.add_argument("system", choices=sorted({system for _, system in SURFACES}))
    parser.add_argument("mode", choices=MODES)
    parser.add_argument("--pairs", type=int, default=12)
    parser.add_argument("--output", required=True, type=Path, help="new JSON file in an existing directory")
    args = parser.parse_args()
    try:
        if args.output.exists() or not args.output.parent.is_dir():
            raise ValueError("expected a new file in an existing directory")
        report = collect(args.baseline, args.candidate, args.pairs, args.backend, args.system, args.mode)
        report.update(schema="cgpui.chart-transfer.v1", system=platform.system(), machine=platform.machine(),
                      gpu_time_measured=False, physical_input=False)
        data = json.dumps(report, indent=2, allow_nan=False)
        with args.output.open("x", encoding="utf-8") as stream:
            stream.write(data + "\n")
    except (OSError, subprocess.SubprocessError, ValueError) as error:
        parser.error(str(error))
    header = report["pairs"][0][0]["header"]
    print(f"{args.mode} {args.backend}/{args.system} {header['adapter']} "
          f"software={header['software']} plot={header['plot']} CPU wall to after_frame")
    for name, row in report["summary"].items():
        if "_p50_" not in name:
            continue
        change = row["median_change"]
        ratio = "n/a" if change is None else f"{change:+.2f}%"
        print(f"{name}={row['medians']} paired={ratio} wins={row['wins']}/{args.pairs}")


if __name__ == "__main__":
    main()
