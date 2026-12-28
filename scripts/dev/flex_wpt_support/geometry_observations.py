"""Multiple checkLayout selections and a live DOMRect equality loop."""
import re

from grid_wpt_support.layout_phases import style
from grid_wpt_support.parsing_literals import unquote


def sections(s):
    # This form uses disjoint, top-level sections. Check the requested scope
    # and presence of a subject for each call before combining its selector.
    seen, targets = set(), []
    while s.starts("checkLayout("):
        s.expect("checkLayout(")
        selector = unquote(s.pop())
        s.expect(");")
        match = re.fullmatch(r"#([\w-]+)(?: \.([\w-]+))?", selector)
        if not match or match[1] in seen:
            raise ValueError("overlapping or invalid checkLayout sections")
        root = s.by_id(match[1])
        if root["parent"] != -1 or root["tag"] != "section":
            raise ValueError("not a top-level section")
        start = s.nodes.index(root)
        end = next((i for i in range(start + 1, len(s.nodes)) if s.nodes[i]["parent"] < 0), len(s.nodes))
        if match[2] and not any(match[2] in n["attrs"].get("class", "").split()
                                for n in s.nodes[start + 1:end]):
            raise ValueError("no subject in requested section")
        seen.add(match[1])
        targets.append(selector)
    if s.pos != len(s.tokens):
        raise ValueError("additional checkLayout section script")
    return [dict(nodes=s.nodes, selector=",".join(targets), outer_grid=True, table_context=True)]


def position(s, before):
    s.expect("var absolute=document.getElementById(")
    node = s.by_id(unquote(s.pop()))
    s.expect(");var beforePosition=absolute.getBoundingClientRect();document.querySelector(")
    selector = unquote(s.pop())
    if not re.fullmatch(r"\.[\w-]+", selector):
        raise ValueError("unsupported resize selector")
    box = s.by_class(selector[1:])[0]
    root = s.nodes.index(box)
    if box["parent"] >= 0 or node["parent"] != root or box.get("text", "").strip():
        raise ValueError("unsupported DOMRect containing block")
    s.expect(").style.height=")
    style(box, "height", unquote(s.pop()))
    s.expect("""; var afterPosition=absolute.getBoundingClientRect();
        for (key in beforePosition) {
          test(function() {
            assert_equals(beforePosition[key], afterPosition[key]);
          }, 'position of ' + key);
        }""")
    s.read_check()
    s.take(";")
    if s.pos != len(s.tokens) or s.observations[0][0] != selector:
        raise ValueError("additional assertion or different selector")
    return [dict(nodes=ns, selector=selector, rectangle=s.nodes.index(node) - root,
                 rect_root=root) for ns in (before, s.nodes)]


def equality(name, source, first, last):
    if first["counts"] != last["counts"] or len(first["boxes"]) != 1:
        raise ValueError("unexpected DOMRect subjects")
    index = source["rectangle"]
    before, after = first["boxes"][0], last["boxes"][0]
    if before == after or index < 1 or index >= first["counts"][0]:
        raise ValueError("missing DOMRect mutation")
    checks = [dict(op="assert_equals", left=dict(box=0, index=index, metric=k),
                   right=dict(box=1, index=index, metric=k))
              for k in ("x", "y", "width", "height", "top", "right", "bottom", "left")]
    return dict(kind="geometry", name=name + " DOMRect", exact=True,
                boxes=[before, after], before=[before, before], counts=first["counts"] * 2, expected=checks)


def replay(name, sources, rows):
    if len(rows) > 1:
        for first, *middle, last in zip(*rows, strict=True):
            if (last["kind"] != "geometry" or first["name"] != last["name"] or
                    first["counts"] != last["counts"] and not sources[-1].get("remove_tail")):
                raise ValueError("changed checkLayout selection")
            last["before"] = first["boxes"]
            if middle:
                last["during"] = [row["boxes"] for row in middle]
        if all(row["before"] == row["boxes"] and not row.get("during") for row in rows[-1]):
            raise ValueError("dynamic mutation not represented in native input")
    if len(rows) == 2 and sources[0].get("check_initial"):
        return [dict(r, name=r["name"] + " (initial)") for r in rows[0]] + rows[1]
    if len(rows) == 2 and "rectangle" in sources[0]:
        rows[-1].append(equality(name, sources[0], rows[0][0], rows[1][0]))
    return rows[-1]
