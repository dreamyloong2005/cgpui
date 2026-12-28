"""Pair S6 Vulkan validation with independent Wayland sync round trips."""
import argparse
import json
import os
import sys

import check_external_image_probe as probe
from wayland_roundtrip import observe


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe")
    parser.add_argument("--runs", type=int, default=1)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--allow-software", action="store_true")
    mode.add_argument("--queue", action="store_true")
    args = parser.parse_args(argv)
    if sys.platform != "linux" or os.environ.get("CGPUI_LINUX_BACKEND") != "wayland":
        parser.error("Requires Linux with CGPUI_LINUX_BACKEND=wayland")
    if not 1 <= args.runs <= 100:
        parser.error("--runs must be between 1 and 100")
    arguments = [args.probe]
    if args.allow_software:
        arguments.append("--allow-software")
    if args.queue:
        arguments.append("--queue")

    failed = 0
    for index in range(1, args.runs + 1):
        print(f"Wayland admission run {index}/{args.runs}", flush=True)
        try:
            status, stats = observe(lambda: probe.main(arguments))
        except (OSError, ValueError) as error:
            print(f"Wayland monitor failed: {error}", file=sys.stderr)
            return 2
        print(json.dumps(dict(run=index, probe_exit=status, **stats)), flush=True)
        failed += status != 0
    print(f"Wayland admission: {args.runs} runs, {failed} failed")
    return int(failed != 0)


if __name__ == "__main__":
    sys.exit(main())
