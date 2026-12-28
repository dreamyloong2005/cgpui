"""Compare base and offscreen installations built from a single native Release result."""

import argparse
import json
from pathlib import Path
import sys

from sdk_consumer_links import archive_members
from sdk_consumer_matrix import consume
from sdk_consumer_stage import ROOT, inputs, stage
from sdk_offscreen_audit import check_install, link_orders


def compare(base, extended):
    """The same unmodified sources consume each prefix without requesting any components."""
    defaults = {"sdk_consumer", "sdk_observation_consumer"}
    if set(base["programs"]) != defaults or not defaults <= extended["programs"].keys():
        raise ValueError("Missing or unexpected default SDK consumers")
    installed = {entry["path"]: entry for entry in extended["files"]}
    for item in base["files"]:
        path = item["path"]
        if path != "lib/cmake/cgpui/cgpuiConfig.cmake" and installed.get(path) != item:
            raise ValueError(f"Base input changed between variants: {path}")
    result = {key: extended[key] - base[key] for key in ("archive_bytes", "extracted_bytes")}
    for name, old in base["programs"].items():
        new = extended["programs"][name]
        for key in ("links", "direct_imports"):
            if old[key] != new[key]:
                raise ValueError(f"Unexpected change in default {name}: {key}")
        result[name] = dict(bytes=new["bytes"] - old["bytes"], identical=old["sha256"] == new["sha256"])
    return result


def loaded(build, name, program, components, windows):
    """Check which optional libraries contributed code, not just the declared link order."""
    members = archive_members(build / (name + ".map"), windows)
    allowed = {Path(path).stem.removeprefix("lib") for path in program["links"]}
    foreign = {lib for lib, _ in members} - allowed
    if foreign:
        raise ValueError(f"{name}: unexpected linked libraries: {sorted(foreign)}")
    expected = {"cgpui_" + part for part, entry in components.items() if entry["library"] in program["links"]}
    optional = {"cgpui_" + part for part in components}
    actual = {lib for lib, _ in members} & optional
    if actual != expected:
        raise ValueError(f"{name}: expected objects from {sorted(expected)}, got {sorted(actual)}")
    # Only the combined samples reference the opt-in backend entry points.
    if name in {"sdk_external_vulkan_consumer", "sdk_external_dx12_consumer"}:
        if any(lib.startswith("cgpui_renderer_") for lib, _ in members):
            raise ValueError(f"{name}: factory pulled in a renderer backend")
    if name == "sdk_vulkan_interop_consumer" and ("cgpui_renderer_vulkan", "vulkan_producer") not in members:
        raise ValueError(f"{name}: missing Vulkan producer renderer")
    if name == "sdk_dx12_interop_consumer" and ("cgpui_renderer_dx12", "dx12_producer") not in members:
        raise ValueError(f"{name}: missing DX12 producer queue")
    return sorted(f"{lib}:{obj}" for lib, obj in members if lib in actual)


def measure(workspace, output, jobs):
    platform = {"win32": "windows", "linux": "linux"}[sys.platform]
    args, base, origin = inputs(workspace, platform, with_offscreen=True)
    output = output.resolve()
    if any(output.is_relative_to(root) for root in (ROOT, workspace.resolve())):
        raise ValueError("Use a fresh directory outside the checkout and build workspace")
    output.mkdir()
    variants = {}
    sample = Path("share/cgpui/sdk_consumer")
    common = output / "base/Local SDK" / sample
    for name in ("base", "offscreen"):
        folder = output / name
        args.with_offscreen = name == "offscreen"
        sdk, receipt = stage(folder, args, base, origin["system_libraries"])
        check_install(receipt, args.with_offscreen, [item["path"] for item in base])
        # Keep the default sample path fixed across builds (MSVC records paths).
        tests, programs = consume(folder, sdk, args, base, origin["compiler"], jobs, common)
        variants[name] = dict(**receipt, tests=tests, programs=programs)
        if args.with_offscreen:
            extra = folder / "standalone"
            cases, consumers = consume(extra, sdk, args, base, origin["compiler"], jobs,
                                       sdk / sample / "offscreen", standalone=link_orders)
            for target, program in consumers.items():
                program["offscreen_members"] = loaded(extra / "build", target, program, receipt["components"],
                                                      platform == "windows")
            tests.extend(cases)
            programs.update(consumers)
    delta = compare(variants["base"], variants["offscreen"])
    if inputs(workspace, platform, with_offscreen=True)[2] != origin:
        raise ValueError("Build inputs changed during the measurement")
    report = dict(schema_version=1, scope="local SDK subsets; not a clean release",
                  origin=origin, variants=variants, delta=delta)
    with (output / "offscreen.json").open("x", encoding="utf-8") as stream:
        json.dump(report, stream, indent=2, allow_nan=False)
    print(json.dumps(delta))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("workspace", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--jobs", type=int, choices=range(1, 9), default=1)
    cli = parser.parse_args()
    measure(cli.workspace, cli.output, cli.jobs)
