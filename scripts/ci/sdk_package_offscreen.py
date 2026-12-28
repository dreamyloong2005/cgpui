"""Reviewed G1/S2-S6 mcpp graph for the optional Windows/Linux SDK group."""

import tomllib


# Ordered package edges, not the union of dependencies used by test probes.
# For example, an S5 recording can use a mesh without S2 or S4 producers.
_OFFSCREEN = {
    "scene-pass": ("renderer",),
    "scene3d": ("renderer", "scene-pass", "ui"),
    "scene-gltf": ("scene3d", "core", "renderer", "scene-pass"),
    "image-filter": ("renderer",),
    "mesh-pass": ("renderer",),
    "compute": ("renderer",),
    "render-graph": ("renderer", "mesh-pass"),
    "native-pass": ("renderer",),
    "native-vulkan": ("native-pass",),
    "external-vulkan": ("native-pass",),
    "native-dx12": ("native-pass",),
    "external-dx12": ("native-pass",),
}


def offscreen_libraries(args, base, dependencies):
    # Metal adapters are workspace-only. Reject them even if native-pass
    # itself is missing, without offering either as an SDK component.
    excluded = _OFFSCREEN.keys() | {"native-metal", "external-metal"}
    names = {lib["name"] for lib in base}
    if (names.intersection("cgpui_" + part.replace("-", "_") for part in excluded)
            or any(lib.get("package") in excluded for lib in base)):
        raise SystemExit("offscreen library in the default SDK graph")
    if not getattr(args, "with_offscreen", False):
        return []
    if args.platform not in ("windows", "linux"):
        raise SystemExit("offscreen SDK components require Windows or Linux")
    if not {"cgpui_core", "cgpui_ui", "cgpui_renderer"} <= names:
        raise SystemExit("offscreen libraries require the SDK core, UI and renderer libraries")

    packages = (args.repo_root / "packages").resolve()
    result = []
    for package, deps in _OFFSCREEN.items():
        if package.endswith("-dx12") and args.platform != "windows":
            continue
        root = packages / package
        part = package.replace("-", "_")
        name = "cgpui_" + part
        manifest = tomllib.loads((root / "mcpp.toml").read_text("utf-8"))
        if (manifest["package"]["namespace"] != "cgpui" or manifest["package"]["name"] != package
                or manifest["targets"].get(name, {}).get("kind") != "lib"
                or dependencies(root, args.platform) != [packages / dep for dep in deps]):
            raise SystemExit(f"unexpected SDK offscreen target or dependencies: {package}")
        # Optional archives precede the shared base for single-pass linkers.
        links = ["cgpui::" + dep.replace("-", "_") for dep in deps if dep in _OFFSCREEN]
        if len(links) != len(deps):
            links.append("cgpui::cgpui")
        result.append(dict(name=name, package=package, component=part, origin="cgpui", requires=links))
    return result


OFFSCREEN_README = """
## Optional offscreen components (experimental)

```cmake
find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS render_graph external_vulkan)
target_link_libraries(app PRIVATE cgpui::render_graph cgpui::external_vulkan)
```

Request scene_pass, scene3d or scene_gltf separately for G1. A render_graph
imports mesh_pass; request image_filter or compute only when needed. The
native_vulkan and external_vulkan adapters independently import native_pass;
Windows also provides native_dx12 and external_dx12. The SDK contains no
application mesh, compute or graph programs and no shader compiler.
Rebuild all providers with matching headers and libraries: the external
image callbacks now carry native fence/timeline points. Vulkan timelines
require the opt-in renderer in cgpui/renderer/vulkan_producer.hpp, two
same-family graphics queues and VK_KHR_timeline_semaphore.
On Windows, cgpui/renderer/dx12_producer.hpp optionally borrows a separate
DIRECT queue shared by producers within one renderer device generation.
Configure the separate sample in share/cgpui/sdk_consumer/offscreen with
cgpui_DIR set to this SDK's lib/cmake/cgpui, then build and run CTest.
"""
