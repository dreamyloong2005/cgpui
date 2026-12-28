"""Use one reviewed optional link graph for the SDK manifest and CMake."""

from pathlib import Path

from sdk_package_content import CONTENT_README
from sdk_package_offscreen import OFFSCREEN_README
from sdk_package_tools import TOOLS_README
from sdk_package_widgets import WIDGETS_README

_GROUPS = {"tools": TOOLS_README, "widgets": WIDGETS_README, "content": CONTENT_README,
           "offscreen": OFFSCREEN_README}


def suffix(args):
    return "".join("-" + key for key in _GROUPS if getattr(args, "with_" + key, False))


def component_readme(args):
    return "".join(text for key, text in _GROUPS.items() if getattr(args, "with_" + key, False))


def consumer_files(args):
    """Never recurse into ignored in-source builds or developer scratch files."""
    yield from ("CMakeLists.txt", "xmake.lua", "main.cpp", "observation.cpp")
    if getattr(args, "with_tools", False):
        yield from ("tools.cpp", "devtools.cpp", "ui_testing.cpp")
    if getattr(args, "with_widgets", False):
        yield "widgets/CMakeLists.txt"
        for case in ("dock", "dates", "viewport", "data_grid", "workspace"):
            yield f"widgets/{case}.cpp"
    if getattr(args, "with_content", False):
        yield from ("content/CMakeLists.txt", "content/notes.hpp", "content/telemetry.hpp")
        for case in ("charts", "markdown", "raster", "notebook"):
            yield f"content/{case}.cpp"
    if getattr(args, "with_offscreen", False):
        yield from ("offscreen/CMakeLists.txt", "offscreen/main.cpp")


def component_manifest(libraries):
    return {lib["component"]: {"library": lib["path"], "package": lib["package"],
                               "target": "cgpui::" + lib["component"],
                               "requires": lib["requires"]}
            for lib in libraries}


def component_config(libraries):
    """Resolve the full local closure before CMake publishes any target."""
    parts = {lib["component"]: lib for lib in libraries}
    if len(parts) != len(libraries):
        raise SystemExit("duplicate SDK component")

    def order(part, stack=()):
        if part not in parts or part in stack:
            raise SystemExit(f"invalid SDK component dependency: {part}")
        for target in parts[part]["requires"]:
            if target != "cgpui::cgpui":
                yield from order(target.removeprefix("cgpui::"), (*stack, part))
        yield part

    lines = [f'set(_cgpui_components "{";".join(parts)}")']
    for part, lib in parts.items():
        closure = ";".join(dict.fromkeys(order(part)))
        links = ";".join(lib["requires"])
        lines += [f'set(_cgpui_file_{part} "{lib["path"]}")',
                  f'set(_cgpui_links_{part} "{links}")',
                  f'set(_cgpui_order_{part} "{closure}")']
    template = Path(__file__).with_name("sdk_components.cmake")
    return "\n".join(lines) + "\n" + template.read_text("utf-8")
