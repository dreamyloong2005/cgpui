"""The external sample's tested link contract, independent of the package generator."""

LEGACY = {"base": (False, False, False), "tools": (True, False, False),
          "widgets": (False, True, False), "tools-widgets": (True, True, False)}
COMBINED = "tools-widgets-content"
VARIANTS = {**LEGACY, "content": (False, False, True), "tools-content": (True, False, True),
            "widgets-content": (False, True, True), COMBINED: (True, True, True)}


def link_orders(base, tools, widgets, content=False):
    """Valid SDK archive orders for each consumer, excluding system libraries."""
    if not base or len(set(base)) != len(base):
        raise ValueError("Expected a nonempty, unique SDK base link order")
    windows = base[0].endswith(".lib")
    cases = {"sdk_consumer": (), "sdk_observation_consumer": ()}
    if tools:
        cases.update(sdk_devtools_consumer=("devtools",), sdk_ui_testing_consumer=("ui_testing",),
                     sdk_tools_consumer=("devtools", "ui_testing"))
    if widgets:
        cases.update(sdk_dock_consumer=("dock",), sdk_dates_consumer=("dates",),
                     sdk_viewport_consumer=("viewport",), sdk_data_grid_consumer=("data_grid", "viewport"),
                     sdk_workspace_consumer=("dock", "dates", "data_grid", "viewport"))
    if content:
        cases.update(sdk_raster_consumer=("raster",), sdk_charts_consumer=("charts", "raster"),
                     sdk_markdown_consumer=("markdown",),
                     sdk_notebook_consumer=("charts", "markdown", "raster"))
    orders = {}
    for name, parts in cases.items():
        optional = [f"lib/cgpui_{part}.lib" if windows else f"lib/libcgpui_{part}.a" for part in parts]
        orders[name] = [optional] if parts == ("viewport",) else [optional + base]
        # CMake may place the independent viewport leaf after Dock's base.
        if name == "sdk_workspace_consumer":
            orders[name].append(optional[:-1] + base + optional[-1:])
    return orders


def test_cases(targets):
    return {name.removeprefix("sdk_").removesuffix("_consumer")
            for name in targets if name != "sdk_consumer"}
