"""Independent image consumer assertions for Phase G and installed SDKs."""

from pathlib import Path
import re

from sdk_consumer_links import archive_members

CASES = ("image", "gif", "gif_only")


def library(name, platform):
    return f"lib/{name}.lib" if platform == "windows" else f"lib/lib{name}.a"


def check_order(paths, platform, layout):
    renderer = library("cgpui_renderer", platform)
    codec = library("cgpui_image_codec", platform)
    if layout not in ("embedded", "split") or len(set(paths)) != len(paths) or renderer not in paths:
        raise ValueError("Missing renderer, duplicate archive or unknown image codec layout")
    if (codec in paths) != (layout == "split") or (codec in paths and paths.index(codec) < paths.index(renderer)):
        raise ValueError("Expected the declared image codec after its GIF consumer")
    return [renderer, codec] if layout == "split" else [renderer]


def check_package(sdk: Path, manifest, platform, layout, *, phase_g=False):
    """Return inspected archives and actual consumer link order, never a sorted set."""
    if (manifest["platform"] != platform or manifest["mode"] != "release" or
            manifest["schema_version"] != (1 if phase_g else 4)):
        raise ValueError("Expected a matching native Release package")
    paths = manifest["libraries"]
    selected = check_order(paths, platform, layout)
    if not phase_g:
        if ([library(name, platform) for name in manifest["link_names"]] != paths
                or manifest["cmake_config"] != "lib/cmake/cgpui/cgpuiConfig.cmake"
                or (platform == "windows" and manifest["msvc_runtime"] != "MD")):
            raise ValueError("Unexpected SDK names, runtime or CMake config")
    pattern = r"lib/(\w+)\.lib" if platform == "windows" else r"lib/lib(\w+)\.a"
    for path in paths:
        match = re.fullmatch(pattern, path, re.ASCII)
        file = sdk / path
        if (not match or match[1].startswith("cgpui_media") or file.resolve() != file or
                not file.is_file() or not file.stat().st_size):
            raise ValueError(f"Invalid, missing or unrelated image link input: {path}")
    codec = library("cgpui_image_codec", platform)
    if codec not in paths and ((sdk / codec).exists() or (sdk / codec).is_symlink()):
        raise ValueError("Undeclared image codec in package")
    return paths, selected if phase_g else paths


def check_members(link_map, platform, layout, case):
    """The still-only executable must not pull the GIF facade or any UI code."""
    if case not in CASES:
        raise ValueError(f"Unknown image consumer: {case}")
    if platform == "macos":
        pattern = r"/lib(cgpui_\w+)\.a(?:\[\d+\])?\(([\w.-]+)\.o\)\s*$"
        members = set(re.findall(pattern, link_map.read_text("utf-8"), re.MULTILINE))
    else:
        members = archive_members(link_map, platform == "windows")
    owner = "cgpui_image_codec" if layout == "split" else "cgpui_renderer"
    required = {(owner, "image_decode_stb")}
    if case != "image":
        required.update(("cgpui_renderer", stem) for stem in ("gif_decode_stb", "gif_metadata"))
    # With function-level elimination a GIF-only link may discard the detector.
    allowed = required | {(owner, "image_format_detection")}
    if not required <= members <= allowed or (case != "gif_only" and members != allowed):
        raise ValueError(f"{case}: unexpected image members: {sorted(members)}")
    return sorted(f"{lib}:{stem}" for lib, stem in members)
