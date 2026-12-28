"""Measure optional component isolation from a local packaging workspace.

Not a release packager. Generates no manifest, clean-tree claim or signed artifact.
Run from an MSVC x64 developer shell with Ninja, or on Linux with GCC and Make.
"""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from xml.etree import ElementTree

from sdk_consumer_cases import COMBINED, VARIANTS, test_cases
from sdk_consumer_content import CONTENT_TARGETS, content_members
from sdk_consumer_inventory import check_install
from sdk_consumer_links import audit_links, audit_orders, calendar_members
from sdk_consumer_stage import ROOT, common_sample, inputs, stage
from sdk_package_provenance import sha256
from size_tools import svg_elf_size, windows


def inspect(build, target, compiler, links):
    win = compiler["id"] == "msvc"
    path = build / (target + (".exe" if win else ""))
    link_map = build / (target + ".map")
    if not link_map.stat().st_size:
        raise ValueError(f"Empty link map for {target}")
    if win:
        details = windows.inspect(path, compiler["path"])
    else:
        details = svg_elf_size.footprint(path.read_bytes(), path.name)
        dynamic = subprocess.check_output(["readelf", "-d", path], text=True)
        details["direct_imports"] = sorted(re.findall(r"\(NEEDED\).*?\[(.*?)\]", dynamic))
        if not details["direct_imports"]:
            raise ValueError("Expected dynamic host libraries")
    if target == "sdk_dates_consumer":
        details["calendar_members"] = calendar_members(link_map, win)
    if target in CONTENT_TARGETS:
        details["content_members"] = content_members(link_map, win, target)
    return dict(bytes=path.stat().st_size, sha256=sha256(path), links=links,
                map_sha256=sha256(link_map), **details)


def checked_cases(path, targets):
    expected = test_cases(targets)
    cases = ElementTree.parse(path).findall("testcase")
    if (len(cases) != len(expected) or {case.get("name") for case in cases} != expected
            or any(case.get("status") != "run" or case.find("skipped") is not None or
                   case.find("failure") is not None or case.find("error") is not None for case in cases)):
        raise ValueError(f"Expected passing CTest cases: {sorted(expected)}")
    return sorted(expected)


def consume(folder, sdk, args, base, compiler, jobs, sample, *, standalone=None):
    win = args.platform == "windows"
    build = folder / "build"
    query = build / ".cmake/api/v1/query"
    query.mkdir(parents=True)
    (query / "codemodel-v2").touch()
    flags = "/MAP /Brepro" if win else "-Wl,-Map,%.map"
    configure = ["cmake", "-S", sample, "-B", build,
                 "-G", "Ninja" if win else "Unix Makefiles", "-DCMAKE_BUILD_TYPE=Release",
                 f"-Dcgpui_DIR={sdk}/lib/cmake/cgpui", f"-DCMAKE_CXX_COMPILER={compiler['path']}",
                 f"-DCMAKE_EXE_LINKER_FLAGS={flags}"]
    if standalone is None:
        configure += [f"-DCGPUI_SDK_TEST_TOOLS={'ON' if args.with_tools else 'OFF'}",
                      f"-DCGPUI_SDK_TEST_WIDGETS={'ON' if args.with_widgets else 'OFF'}",
                      f"-DCGPUI_SDK_TEST_CONTENT={'ON' if args.with_content else 'OFF'}"]
    env = dict(os.environ, LC_ALL="C")
    for key in ("CMAKE_PREFIX_PATH", "CMAKE_TOOLCHAIN_FILE", "CPATH", "CPLUS_INCLUDE_PATH",
                "LIBRARY_PATH", "CXXFLAGS", "CPPFLAGS", "LDFLAGS", "CL", "_CL_", "LINK", "_LINK_"):
        env.pop(key, None)

    def run(command):
        subprocess.run(command, env=env, cwd=folder, check=True, timeout=600)

    run(configure)
    paths = [item["path"] for item in base]
    links = (audit_links(build, sdk, paths, args.with_tools, args.with_widgets, args.with_content)
             if standalone is None else audit_orders(build, sdk, paths, standalone(paths)))
    run(["cmake", "--build", build, "--parallel", str(jobs), "--verbose"])
    test_log = folder / "ctest.xml"
    run(["ctest", "--test-dir", build, "--no-tests=error", "--output-on-failure", "--output-junit", test_log])
    return checked_cases(test_log, links), {n: inspect(build, n, compiler, libs) for n, libs in links.items()}


def measure(workspace, output, jobs, fixed_source=False):
    platform = {"win32": "windows", "linux": "linux"}[sys.platform]
    args, base, origin = inputs(workspace, platform)
    output = output.resolve()
    if any(output.is_relative_to(root) for root in (ROOT, workspace.resolve())):
        raise ValueError("Use a fresh directory outside the checkout and build workspace")
    output.mkdir()
    variants, reference, inputs_seen, staged = {}, {}, {}, {}
    for name, flags in VARIANTS.items():
        args.with_tools, args.with_widgets, args.with_content = flags
        folder = output / name
        sdk, receipt = stage(folder, args, base, origin["system_libraries"])
        check_install(receipt, name, [lib["path"] for lib in base])
        for item in receipt["files"]:
            path = item["path"]
            if path != "lib/cmake/cgpui/cgpuiConfig.cmake" and inputs_seen.setdefault(path, item) != item:
                raise ValueError(f"{name}: staged input changed between variants: {path}")
        staged[name] = sdk, receipt
    # In a separate control run, keep source paths stable as well as bytes.
    # MSVC incorporates source paths in anonymous namespace type names.
    sample_path = Path("share/cgpui/sdk_consumer")
    common = output / "common"
    if fixed_source:
        args.with_tools, args.with_widgets, args.with_content = VARIANTS[COMBINED]
        common_sample(staged[COMBINED][0], common, args)
    for name, (sdk, receipt) in staged.items():
        args.with_tools, args.with_widgets, args.with_content = VARIANTS[name]
        sample = common if fixed_source else sdk / sample_path
        cases, programs = consume(output / name, sdk, args, base, origin["compiler"], jobs, sample)
        for target, binary in programs.items():
            previous = reference.setdefault(target, binary)
            for key in ("links", "direct_imports"):
                if binary[key] != previous[key]:
                    raise ValueError(f"{name}/{target}: changed {key} across SDK variants")
            binary["same_hash_as_first"] = binary["sha256"] == previous["sha256"]
            binary["byte_delta"] = binary["bytes"] - previous["bytes"]
            print(name, target, binary["bytes"], binary["byte_delta"], binary["same_hash_as_first"])
        variants[name] = dict(**receipt, tests=cases, programs=programs)
    if inputs(workspace, platform)[2] != origin:
        raise ValueError("Build inputs changed during the measurement")
    report = dict(schema_version=2, scope="local SDK subsets; not a clean release",
                  fixed_source=fixed_source, origin=origin, variants=variants)
    with (output / "matrix.json").open("x", encoding="utf-8") as stream:
        json.dump(report, stream, indent=2, allow_nan=False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("workspace", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--jobs", type=int, choices=range(1, 9), default=1)
    parser.add_argument("--fixed-source", action="store_true",
                        help="control run: use one identical external sample path for every prefix")
    cli = parser.parse_args()
    measure(cli.workspace, cli.output, cli.jobs, cli.fixed_source)
