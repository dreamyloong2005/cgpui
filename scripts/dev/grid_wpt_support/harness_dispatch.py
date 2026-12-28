"""Route reviewed Grid fixture shapes to focused, inert translators."""

_DISPLAY = {"grid-support-display-001.html", "grid-computed-value-display-floated-items-001.html"}


def probe_for(path):
    if (path.parent.name == "alignment" and
            path.name == "grid-container-baseline-first-item-in-grid-order.html"):
        from .harness_baseline import extract
    elif path.parent.name == "css-grid" and path.name == "grid-layout-properties.html":
        from .harness_properties import extract
    elif path.parent.name == "grid-model" and path.name in _DISPLAY:
        from .harness_display import extract
    elif path.parent.name == "grid-model" and path.name == "grid-item-hit-test.html":
        from .harness_hit import extract
    elif (path.parent.name == "grid-model" and
          path.name == "grid-scrollable-overflow-dynamic-transform-001.html"):
        from .harness_transforms import extract
    elif path.parent.name == "subgrid" and path.name == "repeat-auto-fill-009.html":
        from .harness_subgrid import extract
    elif (path.parent.name == "subgrid" and
          path.name == "subgrid-own-column-gap-does-not-inflate-intrinsic-width.html"):
        from .harness_subgrid import intrinsic_width as extract
    elif path.parent.name == "grid-items" and path.name == "grid-minimum-size-grid-items-021.html":
        from .harness_image_sizes import extract
    elif path.parent.name == "grid-items" and path.name == "grid-item-min-auto-size-001.html":
        from .harness_display import minimums as extract
    elif (path.parent.name == "grid-definition" and
          path.name == "grid-minimum-contribution-with-percentages.html"):
        from .harness_item_sizes import extract
    else:
        return None
    return extract
