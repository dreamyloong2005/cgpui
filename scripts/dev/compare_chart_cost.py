#!/usr/bin/env python3
"""Interleave two trusted lab_charts_cost executables on the same host."""
import argparse
import json
import os
from pathlib import Path
import platform
import subprocess

if __package__:
    from .chart_cost_samples import compare, parse
    from .chart_pairs import interleave
else:
    from chart_cost_samples import compare, parse
    from chart_pairs import interleave


def pin(cpu):
    # Affect only this command and its children. Do not silently fall back
    # to an unpinned comparison if the requested CPU is unavailable.
    if cpu < 0:
        raise ValueError("invalid logical CPU")
    if os.name == "nt":
        import ctypes
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        mask = ctypes.c_size_t
        if cpu >= 8 * ctypes.sizeof(mask):
            raise ValueError("CPU outside the current processor group")
        if not kernel.SetProcessAffinityMask(ctypes.c_void_p(-1), mask(1 << cpu)):
            raise ctypes.WinError(ctypes.get_last_error())
    elif hasattr(os, "sched_setaffinity") and cpu in os.sched_getaffinity(0):
        os.sched_setaffinity(0, {cpu})
    else:
        raise ValueError("cannot pin to this CPU on this system")


def collect(baseline, candidate, count):
    def run(binary):
        output = subprocess.check_output([str(binary)], encoding="utf-8", timeout=60)
        return parse(output)

    return interleave(baseline, candidate, count, run, compare)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--pairs", type=int, default=12)
    parser.add_argument("--cpu", type=int, help="optional logical CPU in this process's allowed set")
    parser.add_argument("--output", required=True, type=Path, help="new JSON file in an existing directory")
    args = parser.parse_args()
    try:
        if args.output.exists():
            raise FileExistsError(args.output)
        if args.cpu is not None:
            pin(args.cpu)
        report = collect(args.baseline, args.candidate, args.pairs)
        report.update(schema="cgpui.chart-cost.v1", cpu=args.cpu, system=platform.system(),
                      machine=platform.machine(), gpu=False, physical_input=False)
        data = json.dumps(report, indent=2, allow_nan=False)
        with args.output.open("x", encoding="utf-8") as stream:
            stream.write(data + "\n")
    except (OSError, subprocess.SubprocessError, ValueError) as error:
        parser.error(str(error))
    for group, metrics in report["summary"].items():
        row = metrics["redraw_p50_us"]
        change = row["median_change"]
        ratio = "n/a" if change is None else f"{change:+.2f}%"
        print(f"{group}: redraw_p50_us={row['medians']} paired={ratio} wins={row['wins']}/{args.pairs}")


if __name__ == "__main__":
    main()
