"""Check installed optional files and target metadata, independently of packaging."""

from sdk_consumer_cases import VARIANTS


_GROUPS = {
    "tools": ("devtools", "ui_testing"),
    "widgets": ("dock", "dates", "viewport", "data_grid"),
    "content": ("charts", "raster", "markdown"),
}
_SAMPLES = {
    "tools": ("tools.cpp", "devtools.cpp", "ui_testing.cpp"),
    "widgets": ("widgets/CMakeLists.txt", "widgets/workspace.cpp", "widgets/dock.cpp",
                "widgets/dates.cpp", "widgets/data_grid.cpp", "widgets/viewport.cpp"),
    "content": ("content/CMakeLists.txt", "content/charts.cpp", "content/raster.cpp",
                "content/markdown.cpp", "content/notebook.cpp", "content/notes.hpp", "content/telemetry.hpp"),
}


def check_install(row, variant, base):
    def archive(part):
        return f"lib/cgpui_{part}.lib" if base[0].endswith(".lib") else f"lib/libcgpui_{part}.a"

    files = {entry["path"] for entry in row["files"]}
    if any(archive(part) in base for group in _GROUPS.values() for part in group):
        raise ValueError("Optional archive in SDK base")
    components = {}
    sources = {"main.cpp", "observation.cpp", "CMakeLists.txt", "xmake.lua"}
    for group, enabled in zip(_GROUPS, VARIANTS[variant], strict=True):
        if not enabled:
            continue
        sources.update(_SAMPLES[group])
        for part in _GROUPS[group]:
            links = [] if part == "viewport" else ["cgpui::cgpui"]
            if part in ("data_grid", "charts"):
                links.insert(0, "cgpui::viewport" if part == "data_grid" else "cgpui::raster")
            components[part] = dict(library=archive(part), target="cgpui::" + part,
                                    package=part.replace("_", "-"), requires=links)
    if row["components"] != components:
        raise ValueError(f"{variant}: unexpected SDK component metadata")
    libraries = set(base) | {info["library"] for info in components.values()}
    if libraries != {p for p in files if p.endswith((".a", ".lib"))}:
        raise ValueError(f"{variant}: unexpected SDK archives")
    if {"share/cgpui/sdk_consumer/" + name for name in sources} != {p for p in files if p.startswith("share/")}:
        raise ValueError(f"{variant}: unexpected installed sample")
