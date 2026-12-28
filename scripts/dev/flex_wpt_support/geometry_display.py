"""Extract authored display for native CSSOM queries."""
import re
from .css_records import query


def display_query(source, styles, index):
    """Recover the subject's authored display *before* item blockification."""
    node = source["nodes"][index]
    attrs, parent = node["attrs"], node["parent"]
    if node["tag"] != "img" or parent < 0 or styles[parent].get("display") not in ("flex", "inline-flex"):
        raise ValueError("unsupported checkLayout display context")
    declarations = ["display:inline"]  # img UA default
    css = re.sub(r"/\*.*?\*/", "", source["css"], flags=re.S)
    for selector, rule in re.findall(r"([^{}]+)\{([^{}]*)\}", css):
        if not re.search(r"\bdisplay\s*:", rule, re.I):
            continue
        match = re.fullmatch(r"\.([\w-]+)", selector.strip())
        if not match:
            raise ValueError("unsupported authored display selector")
        if match[1] in attrs.get("class", "").split():
            declarations.append(rule)
    declarations.append(attrs.get("style", ""))
    return query(node["line"], "cascade", "display",
                 ["display:" + styles[parent]["display"], ";".join(declarations)],
                 attrs["data-expected-display"])
