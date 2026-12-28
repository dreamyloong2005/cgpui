"""Native multiline tests with non-Flex reference tables."""
from . import flow_multiline_columns, flow_multiline_rows
from .flow_multiline_source import documents
from .reference_labels import defaults


def collect(path, row, browser):
    if (path.stem not in {"multiline-shrink-to-fit", "multiline-reverse-wrap-baseline"}
            or path.parent.name != "css-flexbox" or row["type"] != "reftest"):
        return []
    try:
        columns = path.stem == "multiline-shrink-to-fit"
        font = (None, 16) if columns else defaults(browser)
        test, control, ref = documents(path, row, font[1])
        data = flow_multiline_columns.build(test, control) if columns else flow_multiline_rows.build(test, control, font)
        return [dict(kind="flows", name=path.name, reference=ref, **data)]
    except (KeyError, ValueError, TypeError, IndexError, OSError) as exc:
        return [dict(kind="unsupported", name=path.name, reason=f"multiline: {exc}")]


def compare(case, results):
    if case["comparison"] == "multiline-float-rgb":
        return flow_multiline_columns.compare(case, results)
    return flow_multiline_rows.compare(case, results)
