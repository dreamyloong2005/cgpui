"""Optional developer libraries, separate from the SDK's default link graph."""

import tomllib


# The public component spelling is independent of an mcpp member's directory.
_COMPONENTS = {"devtools": "devtools", "ui_testing": "ui-testing"}


def tool_libraries(args, base, dependencies):
    """Only package leaves whose entire dependency is already in the base SDK."""
    names = {lib["name"] for lib in base}
    if names.intersection("cgpui_" + name for name in _COMPONENTS):
        raise SystemExit("developer library in the default SDK graph")
    if not getattr(args, "with_tools", False):
        return []
    if "cgpui_ui" not in names:
        raise SystemExit("developer libraries require the SDK UI library")
    packages = (args.repo_root / "packages").resolve()
    tools = []
    for component, package in _COMPONENTS.items():
        root = packages / package
        manifest = tomllib.loads((root / "mcpp.toml").read_text("utf-8"))
        name = "cgpui_" + component
        if (manifest["package"]["name"] != package or
                manifest["targets"].get(name, {}).get("kind") != "lib" or
                dependencies(root, args.platform) != [packages / "ui"]):
            raise SystemExit(f"unexpected SDK tool target or dependencies: {package}")
        tools.append({"name": name, "package": package, "component": component,
                      "origin": "cgpui", "requires": ["cgpui::cgpui"]})
    return tools


TOOLS_README = """
## Optional development components

Only explicit requests import these targets. Each links the default SDK,
not the other component. The default link order in manifest.json is unchanged.

```cmake
find_package(cgpui 0.1 CONFIG REQUIRED COMPONENTS devtools ui_testing)
target_link_libraries(app PRIVATE cgpui::devtools cgpui::ui_testing)
```

Configure the bundled CMake sample with `-DCGPUI_SDK_TEST_TOOLS=ON` and run
CTest to exercise each library independently and both together in a headless TestApp.
"""
