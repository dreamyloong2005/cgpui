"""Inputs for native table reftests. Neither document contributes to the other."""
from copy import deepcopy
import re

from grid_wpt_support.layout_phases import Stages, style
from grid_wpt_support.parsing_literals import unquote

from . import geometry_table
from .square_source import Source
from .square_local import caption


def _table_rules(nodes, css):
    # table-layout and border-spacing are not in the shared cascade output.
    rules = re.sub(r"/\*.*?\*/", "", css, flags=re.S)
    if re.search(r"@|\\|url\(|:before|:after|::|(?:^|[;{])\s*content\s*:", rules, re.I):
        raise ValueError("unsupported external, generated or conditional CSS")
    fixed = 0
    for selector, decl in re.findall(r"([^{}]+)\{([^{}]*)\}", rules):
        if "table-layout" not in decl.lower():
            continue
        selector = selector.strip()
        if (not re.fullmatch(r"table|\.[\w-]+", selector) or
                not re.search(r"(?:^|;)\s*table-layout\s*:\s*fixed\s*(?:;|$)", decl)):
            raise ValueError("ambiguous table layout cascade")
        fixed += 1
        for n in nodes:
            classes = n["attrs"].get("class", "").split()
            if selector == n["tag"] or selector.startswith(".") and selector[1:] in classes:
                n["fixed"] = True
    if fixed != rules.lower().count("table-layout"):
        raise ValueError("unexpected table layout shorthand")
    geometry_table.declarations(nodes, re.sub(r"table-layout\s*:\s*fixed", "", rules))


def _update(script, nodes):
    s = Stages([script], nodes)
    s.expect("document.body.")
    if s.pop() not in ("offsetHeight", "offsetTop"):
        raise ValueError("missing table layout flush")
    s.expect(";document.getElementById(")
    node = s.by_id(unquote(s.pop()))
    s.expect(").")
    if s.take("classList"):
        s.expect(".add(")
        name = unquote(s.pop())
        s.expect(");")
        attrs = node["attrs"]
        attrs["class"] = (attrs.get("class", "") + " " + name).strip()
    else:
        s.expect("style.display=")
        if unquote(s.pop()) != "block":
            raise ValueError("unsupported table mutation")
        s.expect(";")
        style(node, "display", "block")
    if s.pos != len(s.tokens):
        raise ValueError("additional table statement")
    return s.nodes


def document(path, links, *, reader=Source):
    doc = reader(path, path.parent)
    if doc.refs != links or doc.stack or doc.loose_text:
        raise ValueError("different reference link or unbalanced document")
    if (any(a.keys() - {"xmlns", "lang"} for a in doc.document_attrs.values()) or
            doc.executable and not doc.scripts or not links and doc.scripts):
        raise ValueError("unexpected table event or body styling")
    css = re.sub(r"<!\[CDATA\[(.*?)\]\]>", r"\1", "\n".join(doc.css), flags=re.S)
    _table_rules(doc.nodes, css)
    first, title = caption(doc.nodes)
    stages = [deepcopy(doc.nodes)]
    if doc.scripts:
        stages.append(_update("\n".join(doc.scripts), doc.nodes))
    sources = [dict(css=css, nodes=nodes, selector="*", check_wrapper=True, start=first) for nodes in stages]
    return title, sources
