"""Inert extraction of the authored CSSOM checks in paired subgrid reftests.

No script is executed. A failure in the only supported program appends
diagnostic text, so every resolved track string must match *and* the
unchanged success-path document must still pass its paint comparison.
"""
from pathlib import Path
import re

from .reftest_header import DiagramFixture, stylesheet


def _programs():
    lanes = "grid-lanes/subgrid/grid-subgridded-to-grid-lanes/"
    programs = {
        "subgrid/parent-repeat-auto-fit-001.html": (".grid", "columns", 28),
        "subgrid/parent-repeat-auto-fit-002.html": (".grid", "rows", 28),
        "subgrid/repeat-auto-fill-001.html": (".subgrid", "columns", 28),
        "subgrid/repeat-auto-fill-006.html": (".subgrid", "rows", 21),
        "subgrid/repeat-auto-fill-008.html": (".subgrid", "columns", 20, True),
    }
    for axis in ("column", "row"):
        track = lanes + "track-sizing/" + axis + "-subgrid-auto-"
        suffix = ".html" if axis == "column" else ".tentative.html"
        programs[track + "fill-001.html"] = (".subgrid, .subgrid-auto", axis+"s", 30)
        programs[track + "fill-008" + suffix] = (".subgrid", axis+"s", 20, True)
        programs[track + "fit-001" + suffix] = (".grid-lanes", axis+"s", 28)
    for prefix, axis in (("subgrid/", "columns"), (lanes+"line-names/column-", "columns"),
                         (lanes+"line-names/row-", "rows")):
        for number in ("001", "004"):
            programs[prefix+"line-names-"+number+".html"] = (".subgrid", axis, 1)
        programs[prefix+"line-names-005.html"] = ("div > div", axis, 13)
    return programs


_PROGRAMS = _programs()


def matches(path: Path) -> bool:
    path = Path(path)
    if "css-grid" in path.parts:
        path = Path(*path.parts[path.parts.index("css-grid")+1:])
    return path.as_posix() in _PROGRAMS


class _Document(DiagramFixture):
    script_line = None
    tags = {"div", "x", "i", "item"}

    def handle_starttag(self, tag, attrs):
        fields = dict(attrs)
        if self.script_line is not None or len(fields) != len(attrs):
            raise ValueError("unexpected markup after track reads or duplicate attributes")
        if self.special:
            raise ValueError("nested markup in track metadata")
        if tag in self.tags:
            if fields.keys() - {"class", "style", "id"}:
                raise ValueError("unsupported track diagram element attribute")
        elif tag == "link":
            if fields.get("rel") not in ("author", "help", "match") or fields.keys() - {"rel", "href", "title"}:
                raise ValueError("unexpected track diagram link")
        elif tag == "meta":
            if fields != {"charset": "utf-8"}:
                raise ValueError("unexpected track diagram metadata")
        elif tag not in ("html", "head", "title", "body", "style", "script") or attrs:
            raise ValueError("unsupported track diagram wrapper or script")
        if tag == "script":
            if self.stack:
                raise ValueError("nested track script")
            self.script_line = self.getpos()[0]
        super().handle_starttag(tag, attrs)


def _loop(selector, prop, br):
    # Match the complete loop, including the property access, mismatch
    # predicate, diagnostics and append target. No ignored branches.
    report = selector in (".grid", ".grid-lanes")
    target = "report" if report else "document.body"
    name = "grid" if report else "subgrid"
    newline = r"\n" if report else ""
    extra = '\ndocument.body.appendChild(document.createElement("br"));' if br else ""
    return rf"""[...document.querySelectorAll('{selector}')].forEach(function({name}, i) {{
let actual = window.getComputedStyle({name})['{prop}'];
let expected = expectedResults[i];
if (actual != expected) {{
let err = "{newline}Unexpected getComputedStyle value for {name} " + i + " with className '" + {name}.className + "':" +
" Actual: \"" + actual + "\", Expected: \"" + expected + "\"{newline}";
{target}.appendChild(document.createTextNode(err));{extra}
}}
}});"""


def _indices(nodes, selector):
    # A selector union is deduplicated and returned in document order.
    if selector == "div > div":
        return [i for i, n in enumerate(nodes) if n["tag"] == "div" and n["parent"] >= 0
                and nodes[n["parent"]]["tag"] == "div"]
    classes = {s[1:] for s in selector.split(", ")}
    return [i for i, n in enumerate(nodes)
            if classes.intersection(re.split(r"[ \t\n\f\r]+", n["attrs"].get("class", "")))]


def _reads(doc, selector, axis, count, br=False):
    nodes = doc.nodes
    prop = "grid-template-" + axis
    indices = _indices(nodes, selector)
    if len(indices) != count:
        raise ValueError("unexpected track selector cardinality")
    reports = [i for i, n in enumerate(nodes) if n["attrs"].get("id") == "report"]
    if selector in (".grid", ".grid-lanes"):
        if (reports != [len(nodes)-1] or nodes[-1]["attrs"] != {"id": "report"} or
                nodes[-1]["tag"] != "div" or nodes[-1]["text"] or nodes[-1]["parent"] != -1):
            raise ValueError("missing or ambiguous track report node")
    elif reports:
        raise ValueError("unexpected track report node")

    # Only indentation varies. Split on LF, not arbitrary Unicode line
    # separators, and retain each original literal's exact physical line.
    lines = [line.strip(" \t") for line in doc.scripts[0].split("\n")]
    if (lines[:2] != ["", "const expectedResults = ["] or lines[count+2:count+3] != ["];"]
            or lines[count+3:] != _loop(selector, prop, br).split("\n") + [""]):
        raise ValueError("unexpected track comparison program")
    reads = []
    for offset, index in enumerate(indices, 2):
        literal = re.fullmatch(r'"([a-z0-9.\[\] ]+)",', lines[offset])
        if not literal or not literal[1].strip():
            raise ValueError("expected a literal resolved track list")
        reads.append(dict(index=index, property=prop, expected=literal[1], line=doc.script_line+offset))
    return reads


def source(path: Path, grid: Path):
    name = path.relative_to(grid).as_posix()
    if name not in _PROGRAMS:
        raise ValueError("unknown track diagram")
    doc = _Document(path, grid)
    if (doc.loose_text or doc.stack or doc.special or doc.script_line is None or len(doc.scripts) != 1):
        raise ValueError("incomplete track diagram")
    return dict(selector="*", nodes=doc.nodes, css=stylesheet(doc.css), images=[], check_wrapper=True,
                track_reads=_reads(doc, *_PROGRAMS[name]))
