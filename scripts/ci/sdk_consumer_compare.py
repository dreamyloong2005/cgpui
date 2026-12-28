"""Compare two local SDK matrices. This is not a full release size gate."""

import argparse
import json
from pathlib import Path
import re
import sys

from sdk_consumer_cases import LEGACY, VARIANTS, link_orders, test_cases
from sdk_consumer_inventory import check_install
from size_tools.compare import byte_count, pe_parts, strings


def digest(row, key="sha256"):
    if not re.fullmatch("[a-f0-9]{64}", row[key]):
        raise ValueError(f"Invalid {key}")
    return row[key]


def configuration(report):
    origin = report["origin"]
    platform = origin["platform"]
    runtime = {"windows": "toolchain-coupled", "linux": "host-coupled"}[platform]
    config = origin["configuration"]
    # Initial schema-1 runs always used the relocated source, before the
    # optional fixed-source control was added.
    fixed = report.get("fixed_source", False)
    version = report["schema_version"]
    if (type(version) is not int or version not in (1, 2)
            or report["scope"] != "local SDK subsets; not a clean release"
            or set(report["variants"]) != set(LEGACY if version == 1 else VARIANTS)
            or type(fixed) is not bool or (version == 2 and "fixed_source" not in report)
            or config["profile"] != "release" or not config["fingerprint"]
            or f"-{platform}-" not in config["triple"] or origin["runtime"] != runtime
            or not origin["compiler"]["version"] or not origin["mcpp"]["version"]
            or not strings(origin["system_libraries"])):
        raise ValueError("Incomplete SDK Release matrix")
    return (version, platform, runtime, origin["compiler"], origin["mcpp"], config,
            origin["system_libraries"], fixed)


def inventory(row, variant, base):
    orders = link_orders(base, *VARIANTS[variant])
    if set(row["programs"]) != set(orders) or sorted(row["tests"]) != sorted(test_cases(orders)):
        raise ValueError(f"{variant}: incomplete program or CTest set")
    files = {f["path"]: (byte_count(f, "size"), digest(f)) for f in row["files"]}
    if (not files or len(files) != len(row["files"])
            or sum(n for n, _ in files.values()) != byte_count(row, "extracted_bytes", 1)):
        raise ValueError(f"{variant}: invalid file inventory")
    byte_count(row, "archive_bytes", 1)
    digest(row, "archive_sha256")
    check_install(row, variant, base)
    for target, allowed in orders.items():
        program = row["programs"][target]
        digest(program)
        digest(program, "map_sha256")
        if program["links"] not in allowed or not strings(program["direct_imports"]):
            raise ValueError(f"{variant}/{target}: invalid links or imports")
    return files


def sections(program, windows):
    size = byte_count(program, "bytes", 1)
    if windows:
        parts, extra, _ = pe_parts({"pe": program, "exe_bytes": size})
    else:
        parts = {name: byte_count(program["file_sections"], name) for name in program["file_sections"]}
        extra = byte_count(program, "non_section_bytes")
        if sum(parts.values()) + extra != size:
            raise ValueError("ELF file-backed sections do not match executable size")
    if not parts.get(".text") or "other" in parts:
        raise ValueError("Invalid executable section inventory")
    return dict(parts, other=extra)


def difference(before, after, windows):
    if before["links"] != after["links"]:
        raise ValueError("SDK link orders differ")
    a, b = sections(before, windows), sections(after, windows)
    imports, current = set(before["direct_imports"]), set(after["direct_imports"])
    return dict(before=before["bytes"], after=after["bytes"], delta=after["bytes"] - before["bytes"],
                limit=max(65536, before["bytes"] // 50),
                sections={k: b.get(k, 0) - a.get(k, 0) for k in sorted(a.keys() | b.keys())
                          if a.get(k, 0) != b.get(k, 0)},
                added_imports=sorted(current - imports), removed_imports=sorted(imports - current))


def compare(old, new):
    result = {"schema_version": 1, "review": [], "variants": {}}
    try:
        if configuration(old) != configuration(new):
            raise ValueError("Incompatible SDK measurements")
        windows = old["origin"]["platform"] == "windows"
        result["platform"] = old["origin"]["platform"]
        result["build_results"] = [digest(r["origin"], "result_sha256") for r in (old, new)]
        result["fixed_source"] = old.get("fixed_source", False)
        base = old["variants"]["base"]["programs"]["sdk_consumer"]["links"]
        if not strings(base) or any(not lib.endswith(".lib" if windows else ".a") for lib in base):
            raise ValueError("Invalid base archive order")
        for variant in old["variants"]:
            a, b = old["variants"][variant], new["variants"][variant]
            first, last = (inventory(row, variant, base) for row in (a, b))
            if first.keys() != last.keys() or a["components"] != b["components"]:
                raise ValueError(f"{variant}: SDK contents or components changed")
            changed = sorted(path for path in first if first[path] != last[path])
            if any(path.startswith("share/") or path.endswith(".cmake") for path in changed):
                raise ValueError(f"{variant}: sample or CMake config changed")
            programs = {}
            for target, before in a["programs"].items():
                diff = difference(before, b["programs"][target], windows)
                programs[target] = diff
                if diff["delta"] > diff["limit"] or diff["added_imports"]:
                    result["review"].append(f"{variant}/{target}")
            result["variants"][variant] = dict(programs=programs, changed_files=changed,
                extracted_delta=b["extracted_bytes"] - a["extracted_bytes"],
                archive_delta=b["archive_bytes"] - a["archive_bytes"])
    except (KeyError, TypeError, AttributeError) as exc:
        raise ValueError(f"Invalid SDK matrix: {exc}") from exc
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    try:
        result = compare(*(json.loads(p.read_bytes()) for p in (args.baseline, args.candidate)))
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2))
    sys.exit(1 if result["review"] else 0)
