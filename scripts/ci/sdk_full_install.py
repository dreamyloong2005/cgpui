"""Check all Windows/Linux SDK groups together. Local experiment, not a release."""

import argparse
import json
from pathlib import Path
import sys

from phase_g_image_codec import codec_layout
from sdk_consumer_cases import COMBINED, link_orders, test_cases
from sdk_consumer_matrix import consume, inspect
from sdk_consumer_stage import PACKER, ROOT, inputs, stage
from sdk_image_consumer import consume as consume_images
from sdk_image_contract import CASES, check_order
from sdk_offscreen_audit import check_install, link_orders as offscreen_orders
from sdk_offscreen_matrix import loaded
from sdk_package_provenance import sha256


def artifact_sources(args, base):
    """Bind the installed bytes to the files in the successful invocation."""
    libraries = base + PACKER.optional_libraries(args, base)
    paths = [PACKER.library_file(args.build_dir, lib, args.platform) for lib in libraries]
    sources = {"lib/" + path.name: path for path in paths}
    suffix = ".exe" if args.platform == "windows" else ""
    for program in args.executable:
        path = args.build_dir / "bin" / (program + suffix)
        sources["bin/" + path.name] = path
    for header in (args.repo_root / "include/cgpui").rglob("*"):
        if header.is_file():
            sources[header.relative_to(args.repo_root).as_posix()] = header
    return sources


def source_hashes(sources):
    for source in sources.values():
        if source.resolve() != source:
            raise ValueError(f"Redirected SDK input: {source.name}")
    return {name: sha256(path) for name, path in sources.items()}


def check_files(sdk, receipt, hashes):
    if (PACKER.file_entries(sdk) != receipt["files"] or (sdk / "manifest.json").exists()
            or (sdk / "release-manifest.json").exists()):
        raise ValueError("Relocated installation changed during consumption")
    files = {entry["path"]: entry["sha256"] for entry in receipt["files"]}
    for name, digest in hashes.items():
        if files.get(name) != digest:
            raise ValueError(f"Changed SDK build input: {name}")


def consumers(output, sdk, args, base, receipt, compiler, jobs):
    platform = args.platform
    paths = [item["path"] for item in base]
    check_install(receipt, True, paths, variant=COMBINED)
    layout = codec_layout(ROOT, platform)
    check_order(paths, platform, layout)
    sample = sdk / "share/cgpui/sdk_consumer"
    tests, programs = consume(output, sdk, args, base, compiler, jobs, sample)
    extra = output / "standalone"
    cases, standalone = consume(extra, sdk, args, base, compiler, jobs, sample / "offscreen",
                                standalone=offscreen_orders)
    for name, program in standalone.items():
        program["offscreen_members"] = loaded(extra / "build", name, program, receipt["components"],
                                               platform == "windows")
    tests.extend(cases)
    programs.update(standalone)

    # Scan definitions in every installed archive, but the three image probes
    # must link only the default interface, even with all components present.
    archives = paths + [item["library"] for item in receipt["components"].values()]
    images = consume_images(output, sdk, platform, layout, archives, paths, compiler=compiler["path"])
    tests.extend(images["tests"])
    for name, row in images["programs"].items():
        facts = inspect(output / "images-build", name, compiler, images["links"][name])
        if (facts["bytes"], facts["sha256"]) != (row["bytes"], row["sha256"]):
            raise ValueError(f"Changed image consumer: {name}")
        programs[name] = dict(row, **facts)
    expected = link_orders(paths, True, True, True) | offscreen_orders(paths)
    expected.update({f"sdk_{case}_consumer": [paths] for case in CASES})
    if (programs.keys() != expected.keys() or sorted(tests) != sorted(test_cases(expected))
            or any(programs[name]["links"] not in orders for name, orders in expected.items())):
        raise ValueError("Incomplete full-install test or link matrix")
    return dict(layout=layout, symbols=images["symbols"], programs=programs, tests=sorted(tests))


def measure(workspace, output, jobs):
    output = output.resolve()
    if any(output.is_relative_to(root) for root in (ROOT, workspace.resolve())):
        raise ValueError("Use a new directory outside the checkout and build workspace")
    if output.exists():
        raise FileExistsError(output)
    platform = {"win32": "windows", "linux": "linux"}[sys.platform]
    args, base, origin = inputs(workspace, platform, full=True)
    hashes = source_hashes(artifact_sources(args, base))
    sdk, receipt = stage(output, args, base, origin["system_libraries"])
    check_files(sdk, receipt, hashes)
    result = consumers(output, sdk, args, base, receipt, origin["compiler"], jobs)
    if inputs(workspace, platform, full=True)[2] != origin or source_hashes(artifact_sources(args, base)) != hashes:
        raise ValueError("Build changed during full SDK consumption")
    check_files(sdk, receipt, hashes)
    archive = output / ("local.zip" if platform == "windows" else "local.tar.gz")
    if sha256(archive) != receipt["archive_sha256"]:
        raise ValueError("Local archive changed during consumption")
    report = dict(schema_version=1, scope="local all-component installation; not a clean release",
                  origin=origin, **receipt, **result)
    with (output / "full-install.json").open("x", encoding="utf-8") as stream:
        json.dump(report, stream, indent=2, allow_nan=False)
    print(result["layout"], len(base) + len(receipt["components"]), "archives,", len(result["programs"]), "links,",
          len(result["tests"]), "passing tests")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("workspace", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--jobs", type=int, choices=range(1, 9), default=1)
    cli = parser.parse_args()
    measure(cli.workspace, cli.output, cli.jobs)
