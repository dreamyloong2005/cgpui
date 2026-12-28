"""Independent installed-file and static link contracts for offscreen SDK consumers."""

import re

from sdk_consumer_cases import COMBINED
from sdk_consumer_inventory import check_install as check_base_install


# Audit targets, not package manifests: an adapter imports the common native
# pass, never its sibling. The base interface expands only after all archives.
_REQUIRES = {
    "scene_pass": ("cgpui",),
    "scene3d": ("scene_pass", "cgpui"),
    "scene_gltf": ("scene3d", "scene_pass", "cgpui"),
    "image_filter": ("cgpui",),
    "mesh_pass": ("cgpui",),
    "compute": ("cgpui",),
    "render_graph": ("mesh_pass", "cgpui"),
    "native_pass": ("cgpui",),
    "native_vulkan": ("native_pass",),
    "external_vulkan": ("native_pass",),
    "native_dx12": ("native_pass",),
    "external_dx12": ("native_pass",),
}


def _components(base):
    if not isinstance(base, list) or not base or not all(isinstance(item, str) for item in base):
        raise ValueError("Expected a nonempty SDK base archive order")
    windows = base[0].endswith(".lib")
    pattern = r"lib/[a-z0-9_-]+\.lib" if windows else r"lib/lib[\w.-]+\.a"
    if len(set(base)) != len(base) or not all(re.fullmatch(pattern, path) for path in base):
        raise ValueError("Invalid or duplicate SDK base archives")

    def archive(part):
        return f"lib/cgpui_{part}.lib" if windows else f"lib/libcgpui_{part}.a"

    # Check the supplied base independently of the installed file list.
    for part in (*_REQUIRES, "native_metal", "external_metal"):
        if archive(part) in base:
            raise ValueError(f"Offscreen archive in SDK base: {archive(part)}")
    result = {}
    for part, deps in _REQUIRES.items():
        if windows or not part.endswith("_dx12"):
            result[part] = dict(library=archive(part), target="cgpui::" + part, package=part.replace("_", "-"),
                                requires=["cgpui::" + dep for dep in deps])
    return result


def check_install(receipt, enabled: bool, base: list[str], *, variant="base") -> None:
    """Accept the full installation only when explicitly requested alongside offscreen."""
    if type(enabled) is not bool:
        raise ValueError("Expected a boolean offscreen flag")
    if variant != "base" and (variant != COMBINED or not enabled):
        raise ValueError("Expected a base SDK or the combined SDK with offscreen")
    components = _components(base)
    if not enabled:
        components = {}
    metadata = receipt.get("components") if isinstance(receipt, dict) else None
    if not isinstance(metadata, dict) or any(metadata.get(k) != v for k, v in components.items()):
        raise ValueError("Unexpected offscreen SDK component metadata")
    extras = {info["library"] for info in components.values()}
    if enabled:
        extras.update("share/cgpui/sdk_consumer/offscreen/" + name for name in ("CMakeLists.txt", "main.cpp"))
    files = receipt.get("files")
    if not isinstance(files, list) or not all(isinstance(item, dict) and isinstance(item.get("path"), str)
                                              for item in files):
        raise ValueError("Invalid SDK file inventory")
    paths = {entry["path"] for entry in files}
    if len(paths) != len(files):
        raise ValueError("Duplicate SDK file in inventory")
    if any(path.lower().endswith((".lib", ".a")) and not path.endswith((".lib", ".a")) for path in paths):
        raise ValueError("Noncanonical SDK archive extension")
    if not extras <= paths:
        raise ValueError(f"Missing offscreen SDK files: {sorted(extras - paths)}")
    suffix = ".exe" if base[0].endswith(".lib") else ""
    demos = {"bin/hello_window" + suffix, "bin/example_workbench" + suffix} if variant == COMBINED else set()
    if {p for p in paths if p.lower().startswith("bin/") or p.lower().endswith(".exe")} != demos:
        raise ValueError("Unexpected SDK demo inventory")
    # Strip only the verified offscreen additions; validate everything else as one legacy variant.
    remaining = [entry for entry in files if entry["path"] not in extras]
    legacy = {k: v for k, v in metadata.items() if k not in components}
    check_base_install(dict(components=legacy, files=remaining), variant, base)


def link_orders(base: list[str]) -> dict[str, list[list[str]]]:
    """Only the standalone offscreen sample; do not extend the legacy matrix."""
    components = _components(base)
    cases = {name: (name,) for name in components}
    cases["graph_pipeline"] = ("render_graph", "image_filter", "compute")
    cases["vulkan_interop"] = ("native_vulkan", "external_vulkan")
    if "native_dx12" in components:
        cases["dx12_interop"] = ("native_dx12", "external_dx12")
    result = {}
    for name, direct in cases.items():
        # CMake preserves the direct link order, then places a shared
        # prerequisite once, after the last consumer that needs it.
        ordered = list(direct)
        for part in ordered:
            for dep in _REQUIRES[part]:
                if dep != "cgpui" and dep not in ordered:
                    ordered.append(dep)
        archives = [components[part]["library"] for part in ordered]
        result[f"sdk_{name}_consumer"] = [archives + base]
    return result
