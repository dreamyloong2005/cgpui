"""Object boundaries of the headless R2 consumers (MSVC and GNU ld maps)."""

from sdk_consumer_links import archive_members


CONTENT_TARGETS = {"sdk_" + part + "_consumer" for part in ("charts", "raster", "markdown", "notebook")}

# Both telemetry samples use ordinary series. Neither requests candles,
# interactive input or a second upload representation.
_OPTIONAL_CHART_OBJECTS = {
    "input", "keyboard_pick", "keyboard_brush", "compact_upload", "market", "market_raster", "chart_market",
}

# Only the document and edit model belong in these samples. Require review
# before a new object (including fence styling or preview) joins either link.
_MARKDOWN_MODEL = {
    "document", "document_blocks", "document_lines", "line_index", "table",
    "editor", "editor_blocks", "editor_commands", "editor_cursor", "editor_table", "editor_table_columns",
    "editor_table_alignment", "editor_search",
}


def content_members(link_map, windows, target):
    members = archive_members(link_map, windows)
    if target not in CONTENT_TARGETS:
        raise ValueError(f"Unknown content consumer: {target}")
    required = set()
    if target != "sdk_markdown_consumer":
        required.add(("cgpui_raster", "batch"))
    if target in ("sdk_markdown_consumer", "sdk_notebook_consumer"):
        required.update(("cgpui_markdown", name) for name in ("document", "editor"))
    if target in ("sdk_charts_consumer", "sdk_notebook_consumer"):
        required.update(("cgpui_charts", name) for name in ("chart", "pick", "scale"))
    if target == "sdk_charts_consumer":
        required.update(("cgpui_charts", name) for name in ("paint", "tick_label"))
    if not required <= members:
        raise ValueError(f"{target}: missing content objects: {sorted(required - members)}")
    allowed_libs = {lib for lib, _ in required}
    if target == "sdk_charts_consumer":
        allowed_libs.update(("cgpui_ui", "cgpui_renderer", "cgpui_platform", "cgpui_core"))
    for lib, name in members:
        # Editing notes needs the shared forward walk, not TextModel state,
        # selection, composition or history. Charts-only painting is separate.
        if (target in ("sdk_markdown_consumer", "sdk_notebook_consumer") and
                (lib, name) in {("cgpui_core", "utf8"), ("cgpui_ui", "text_grapheme")}):
            continue
        if (lib not in allowed_libs or
                (lib == "cgpui_markdown" and name not in _MARKDOWN_MODEL) or
                (lib == "cgpui_charts" and (name in _OPTIONAL_CHART_OBJECTS or
                 (target == "sdk_notebook_consumer" and name in {"paint", "label", "tick_label", "semantics"}))) or
                (lib == "cgpui_ui" and name.startswith(("runtime_", "search_field")))):
            raise ValueError(f"{target}: unexpected linked object {lib}:{name}")
    return sorted(f"{lib}:{name}" for lib, name in members)
