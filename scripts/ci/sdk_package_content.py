"""Reviewed R2 content components, independent of tools and workspace widgets."""

import tomllib


# The first tuple is in mcpp manifest order. The second is the installed
# link interface: the consuming archive must precede its dependencies.
# Both UI and renderer are already part of the platform-specific base.
_CONTENT = {
    "raster": (("renderer",), ("cgpui",)),
    "charts": (("ui", "raster"), ("raster", "cgpui")),
    "markdown": (("ui",), ("cgpui",)),
}


def content_libraries(args, base, dependencies):
    names = {lib["name"] for lib in base}
    if names.intersection("cgpui_" + part for part in _CONTENT):
        raise SystemExit("content library in the default SDK graph")
    if not getattr(args, "with_content", False):
        return []
    if not {"cgpui_ui", "cgpui_renderer"} <= names:
        raise SystemExit("content libraries require the SDK UI and renderer libraries")

    packages = (args.repo_root / "packages").resolve()
    result = []
    for part, (deps, interface) in _CONTENT.items():
        root = packages / part
        manifest = tomllib.loads((root / "mcpp.toml").read_text("utf-8"))
        name = "cgpui_" + part
        if (manifest["package"]["name"] != part or
                manifest["targets"].get(name, {}).get("kind") != "lib" or
                dependencies(root, args.platform) != [packages / dep for dep in deps]):
            raise SystemExit(f"unexpected SDK content target or dependencies: {part}")
        result.append(dict(name=name, package=part, component=part, origin="cgpui",
                           requires=["cgpui::" + dep for dep in interface]))
    return result


CONTENT_README = """
## Optional content components

```cmake
find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS charts markdown)
target_link_libraries(app PRIVATE cgpui::charts cgpui::markdown)
```

Charts imports cgpui::raster automatically. Request raster separately for
direct drawing without charts. Markdown does not require either library.
Configure the bundled sample with `-DCGPUI_SDK_TEST_CONTENT=ON` and run
CTest for the three individual cases and the combined notebook.
"""
