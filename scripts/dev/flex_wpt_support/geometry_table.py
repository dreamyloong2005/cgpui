"""Formatting roles for the restricted native table measurement host."""
import re

TAGS = {"table", "tbody", "thead", "tfoot", "tr", "th", "td", "caption"}
ROLES = {"table": 1, "table-cell": 2, "table-caption": 3, "table-row": 5, "table-row-group": 6}


def attributes(node, tag, attrs):
    if tag not in TAGS:
        return
    for key, raw in attrs:
        if key in ("cellpadding", "cellspacing") and tag == "table" and raw == "0":
            node["attrs"][key] = raw
        elif key not in node["attrs"]:
            raise ValueError("unknown table attribute")


def declarations(nodes, css):
    # These two properties are not exposed by the shared hidden cascade.
    # Accept only simple unconditional rules that apply to all such tables.
    if not any(n["tag"] == "table" for n in nodes):
        return
    rules = re.sub(r"/\*.*?\*/", "", css, flags=re.S)
    if re.search(r"caption-side|border-collapse|table-layout", rules, re.I):
        raise ValueError("needs full table cascade")
    if "border-spacing" not in rules.lower():
        return
    matches = re.findall(r"([^{}]+)\{([^{}]*?border-spacing[^{}]*)\}", rules, re.I)
    if not matches or rules.lower().count("border-spacing") != len(matches):
        raise ValueError("ambiguous table cascade")
    for selector, declarations in matches:
        if not re.search(r"(?:^|;)\s*border-spacing\s*:\s*0(?:px)?\s*(?:;|$)", declarations):
            raise ValueError("unsupported table spacing")
        for n in nodes:
            if n["tag"] != "table":
                continue
            ancestors = []
            at = n["parent"]
            while at >= 0:
                ancestors.append(nodes[at])
                at = nodes[at]["parent"]
            prefix = selector.split()
            if (prefix == ["table"] or len(prefix) == 2 and prefix[1] == "table" and
                    any(prefix[0] == a["tag"] or prefix[0] in ["." + c for c in
                        a["attrs"].get("class", "").split()] for a in ancestors)):
                n["zero_spacing"] = True
            else:
                raise ValueError("non-global table spacing")


def table_inputs(box, node, display):
    if display not in ROLES:
        return False
    raw = node["attrs"].get("style", "").lower()
    if re.search(r"border-collapse", raw):
        raise ValueError("unsupported table layout mode")
    role = ROLES[display]
    if node.get("table_series"):
        box["table_series"] = True
    if "cell_atoms" in node:
        box.update(node["cell_atoms"])
    if "table-layout" in raw:
        if (role != 1 or node.get("offsets") or node["text"].strip() or raw.count("table-layout") != 1 or
                not re.search(r"(?:^|;)\s*table-layout\s*:\s*fixed\s*(?:;|$)", raw)):
            raise ValueError("unsupported fixed table contents")
        box["table_fixed"] = True
    if role == 1:
        spacing = 2 if node["tag"] == "table" else 0
        if "cellspacing" in node["attrs"] or node.get("zero_spacing"):
            spacing = 0
        if "border-spacing" in raw:
            if not re.search(r"(?:^|;)\s*border-spacing\s*:\s*0(?:px)?\s*(?:;|$)", raw):
                raise ValueError("unsupported table spacing")
            spacing = 0
        box["table_spacing"] = spacing
    if role == 3 and "caption-side" in raw:
        if not re.search(r"(?:^|;)\s*caption-side\s*:\s*bottom\s*(?:;|$)", raw):
            raise ValueError("unsupported caption side")
        role = 4
    box["table_role"] = role
    return True
