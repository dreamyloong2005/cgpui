"""Reviewed R1 widget components. These are optional even in a widgets SDK."""

import tomllib


# Component: (member name, ordered direct dependencies). The member directory
# is data_grid, but mcpp puts the archive under the package name data-grid.
_WIDGETS = {
    "viewport": ("viewport", ()),
    "data_grid": ("data-grid", ("viewport", "ui")),
    "dates": ("dates", ("ui",)),
    "dock": ("dock", ("ui",)),
}


def widget_libraries(args, base, dependencies):
    """Reject graph drift, including platform-specific and default edges."""
    names = {lib["name"] for lib in base}
    if names.intersection("cgpui_" + part for part in _WIDGETS):
        raise SystemExit("widget library in the default SDK graph")
    if not getattr(args, "with_widgets", False):
        return []
    if "cgpui_ui" not in names:
        raise SystemExit("widget libraries require the SDK UI library")
    packages = (args.repo_root / "packages").resolve()
    result = []
    for component, (package, deps) in _WIDGETS.items():
        root = packages / component
        manifest = tomllib.loads((root / "mcpp.toml").read_text("utf-8"))
        name = "cgpui_" + component
        if (manifest["package"]["name"] != package or
                manifest["targets"].get(name, {}).get("kind") != "lib" or
                dependencies(root, args.platform) != [packages / dep for dep in deps]):
            raise SystemExit(f"unexpected SDK widget target or dependencies: {package}")
        requires = ["cgpui::cgpui" if dep == "ui" else f"cgpui::{dep}" for dep in deps]
        result.append({"name": name, "package": package, "component": component,
                       "origin": "cgpui", "requires": requires})
    return result


WIDGETS_README = """
## Optional workspace widgets

```cmake
find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS dock data_grid dates)
target_link_libraries(app PRIVATE cgpui::dock cgpui::data_grid cgpui::dates)
```

Only request the components you use. DataGrid brings in cgpui::viewport
automatically. The viewport component is also usable by itself without the
UI stack. None of these components requires the developer tools.
Configure the bundled sample with `-DCGPUI_SDK_TEST_WIDGETS=ON` and run
CTest for the four individual cases and their workspace combination.
"""
