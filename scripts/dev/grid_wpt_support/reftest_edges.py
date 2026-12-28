"""Two literal item.style assignments separated by offsetLeft layout flushes."""
import re

from . import ahem_reference, reference
from .reftest_header import DiagramFixture, stylesheet

PATH = re.compile(r"grid-items/grid-items-percentage-(?:margins|paddings)-(?:00[3-9]|01[0-4])\.html")
CHANGE = re.compile(r'\s*item\.offsetLeft;\s*item\.style\.(width|height|margin|padding)\s*=\s*'
                    r'"(auto|\d+(?:px|%)(?: \d+(?:px|%))?)";')


class Document(DiagramFixture):
    scripts_seen = 0

    def handle_starttag(self, tag, attrs):
        if any(k.startswith("on") for k, _ in attrs) or self.scripts_seen:
            raise ValueError("unexpected event or markup after edge updates")
        if tag == "script":
            if attrs or self.stack:
                raise ValueError("expected an inline edge script")
            self.scripts_seen += 1
        super().handle_starttag(tag, attrs)


def source(path, grid):
    fixture = Document(path, grid)
    nodes = fixture.nodes
    if (fixture.loose_text or fixture.stack or fixture.scripts_seen != 1 or len(fixture.scripts) != 1
            or any(fixture.document_attrs.values()) or len(nodes) < 4
            or [i for i, n in enumerate(nodes) if n["attrs"].get("id") == "item"] != [len(nodes)-1]
            or nodes[-1]["parent"] != len(nodes)-2 or any("image" in n for n in nodes)):
        raise ValueError("unsupported dynamic Grid item document")
    css = stylesheet(fixture.css)
    if re.search(r"!\s*important", css, re.I) or any("style" in node["attrs"] for node in nodes):
        raise ValueError("ambiguous dynamic Grid cascade")
    script, changes = fixture.scripts[0], []
    for _ in range(2):
        match = CHANGE.match(script)
        if not match:
            raise ValueError("expected two literal Grid item flushes")
        changes.append(match.groups())
        script = script[match.end():]
    if script.strip() or changes[0][0] != changes[1][0] or changes[0] == changes[1]:
        raise ValueError("unsupported dynamic Grid item program")
    return dict(selector="*", nodes=nodes, css=css, images=[], check_wrapper=True, edge_changes=changes)


def _underlay(nodes, styles, i):
    frame, child = styles[i:i+2]
    allowed = ahem_reference.METRICS | {"width", "height", "background-color"}
    if (nodes[i]["parent"] != -1 or nodes[i+1]["parent"] != i or nodes[i]["text"].strip()
            or any(n["tag"] != "div" for n in nodes[i:i+2])
            or any(s.get("display", "block") != "block" for s in (frame, child))
            or frame.get("position") != "absolute" or frame.get("z-index") != "-1"
            or frame.keys() - allowed - {"position", "z-index", "grid-template-rows"}
            or not {"width", "height"} <= frame.keys()
            or child.keys() - allowed - {"min-width", "min-height"} -
            {k+"-"+s for s in reference.SIDES for k in ("padding", "margin")}):
        raise ValueError("unexpected edge underlay")
    width, height = (reference.length(frame[k]) for k in ("width", "height"))
    layers = reference.frame(frame, 0, 0, width, height, [0]*4)
    def edges(key):
        return [reference.length(child.get(key+"-"+side, "0px")) for side in reference.SIDES]
    mt, mr, mb, ml = edges("margin")
    pt, pr, pb, pl = edges("padding")
    # This absolute block establishes a BFC. The child's margins do not
    # collapse with it. An unbreakable Ahem letter may overflow the block.
    w = max(0, width-ml-mr-pl-pr)
    if "width" in child:
        w = reference.length(child["width"])
    w = max(w, reference.length(child.get("min-width", "0px")))
    text = nodes[i+1]["text"].strip(reference.SPACE)
    ink, h = [], 0
    if text:
        if not re.fullmatch("[A-Z]", text):
            raise ValueError("unsupported edge underlay text")
        ink, h = ahem_reference.runs(text, child, ml+pl, mt+pt, float("inf"))
    if "height" in child:
        h = reference.length(child["height"])
    h = max(h, reference.length(child.get("min-height", "0px")))
    return layers + reference.frame(child, ml, mt, w+pl+pr, h+pt+pb, [0]*4) + ink


def request(nodes, styles, ref, ref_styles, name, changes, build, caption):
    _, start = caption(nodes, styles)
    if (len(nodes) != start+4 or styles[-2].get("display") != "grid"
            or nodes[-2]["parent"] != -1 or styles[-2].keys() - ahem_reference.METRICS -
            {"width", "grid-template-rows", "grid-template-columns", "background-color"} or
            styles[-1].keys() & {"position", "z-index", "box-sizing"}):
        raise ValueError("expected a single dynamic Grid item")
    key, final = changes[-1]
    if key in ("margin", "padding"):
        values = final.split()
        valid = all(styles[-1].get(key+"-"+side, "0px") == values[j % len(values)]
                    for j, side in enumerate(reference.SIDES))
    else:
        valid = styles[-1].get(key, "auto") == final
    if not valid:
        raise ValueError("expected restored Grid item style")
    layers = _underlay(nodes, styles, start)
    tree = [*nodes[:start], nodes[-2], dict(nodes[-1], parent=start)]
    result = build(tree, styles[:start]+styles[-2:], ref, ref_styles, name)
    before, after = (k+":"+v for k, v in changes)
    result.update(property="item-edge-reflow", underlying=before, to=after, backdrop=layers)
    return result
