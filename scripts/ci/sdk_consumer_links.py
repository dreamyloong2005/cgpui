"""Check the generated Release link inputs of the installed SDK sample, not its source."""

import json
from pathlib import Path
import re
import shlex

from sdk_consumer_cases import link_orders

# MSVC and the Windows SDK supply bare library names. Imported CGPUI archives
# must instead resolve to files inside the selected installation.
_SYSTEM_LIBS = {f"{name}.lib" for name in (
    "kernel32 user32 gdi32 winspool shell32 ole32 oleaut32 uuid comdlg32 advapi32 "
    "imm32 dwrite uiautomationcore dwmapi uxtheme dcomp d3d12 dxgi dxguid d3d11"
).split()}


def _targets(build):
    reply = build / ".cmake/api/v1/reply"
    indexes = sorted(reply.glob("index-*.json"))
    if not indexes:
        raise ValueError("Missing CMake File API reply; request codemodel-v2 before configuring")

    def read(name):
        return json.loads((reply / name).read_bytes())

    model, = [item for item in read(indexes[-1])["objects"]
              if item["kind"] == "codemodel" and item["version"]["major"] == 2]
    config, = read(model["jsonFile"])["configurations"]
    if config["name"] != "Release":
        raise ValueError("Expected a single Release configuration")
    for entry in config["targets"]:
        target = read(entry["jsonFile"])
        if target["type"] != "EXECUTABLE" or target["name"] != entry["name"]:
            raise ValueError(f"Invalid SDK consumer target: {entry['name']}")
        yield target


def _archives(target, build, sdk, windows, frameworks):
    for entry in target["link"]["commandFragments"]:
        if entry["role"] != "libraries":
            continue
        fragment = entry["fragment"]
        if frameworks and fragment in {f"-framework {name}" for name in frameworks}:
            continue
        # Ninja/MSVC paths use backslashes, not POSIX escape sequences.
        for word in shlex.split(fragment.replace("\\", "/") if windows else fragment):
            if windows and word.lower() in _SYSTEM_LIBS:
                continue
            if not windows and word.startswith("-l") and not word.startswith(
                    ("-lcgpui", "-llunasvg", "-lplutovg", "-l:")):
                continue
            path = build / word
            if not path.is_file() or path.is_symlink() or not path.resolve().is_relative_to(sdk):
                raise ValueError(f"{target['name']}: missing or foreign library: {word}")
            yield path.resolve().relative_to(sdk).as_posix()


def audit_links(build: Path, sdk: Path, base: list[str], tools: bool, widgets: bool,
                content: bool = False) -> dict[str, list[str]]:
    """Read a single-config codemodel-v2 reply and return ordered SDK-relative archive paths."""
    return audit_orders(build, sdk, base, link_orders(base, tools, widgets, content))


def audit_orders(build, sdk, base, expected, *, frameworks=()):
    cases = dict(expected)
    windows = base[0].endswith(".lib")
    result = {}
    for target in _targets(build):
        name = target["name"]
        if name not in cases:
            raise ValueError(f"Unexpected or duplicate SDK consumer: {name}")
        orders = cases.pop(name)
        actual = list(_archives(target, build, sdk.resolve(), windows, frameworks))
        if actual not in orders:
            raise ValueError(f"{name}: expected one of {orders}, linked {actual}")
        result[name] = actual
    if cases:
        raise ValueError(f"Missing SDK consumers: {sorted(cases)}")
    return result


def archive_members(link_map: Path, windows: bool):
    """Use loaded archive members, not the presence of an archive in the link line."""
    pattern = (r"\b(cgpui_\w+):([\w.-]+)\.obj\s*$" if windows else
               r"^\S.*/lib(cgpui_\w+)\.a\(([\w.-]+)\.o\)\s*$")
    return set(re.findall(pattern, link_map.read_text("utf-8", errors="replace"), re.MULTILINE))


def calendar_members(link_map: Path, windows: bool) -> list[str]:
    """Check the headless calendar's object boundary, not the UI library list."""
    members = archive_members(link_map, windows)
    objects = {obj for lib, obj in members if lib == "cgpui_dates"}
    if any(lib != "cgpui_dates" for lib, _ in members):
        raise ValueError("Headless calendar linked another CGPUI library's objects")
    if not {"layout", "picker", "selection"} <= objects or not objects <= {
            "layout", "picker", "selection", "civil", "format"}:
        raise ValueError(f"Unexpected headless calendar objects: {sorted(objects)}")
    return sorted({f"{lib}:{obj}" for lib, obj in members})
