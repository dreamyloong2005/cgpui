"""First-line inline-table and last-line inline-block reference panels."""
from .reference_alignment_source import Alignment, geometry, pair, run
from .position_style import px
from .self_ink_plan import attach


class Lines(Alignment):
    def handle_starttag(self, tag, attrs):
        if tag == "i" and not dict(attrs).keys() - {"class"} or tag == "table" and (
                dict(attrs).get("cellspacing") == dict(attrs).get("cellpadding") == "0" and
                not dict(attrs).keys() - {"cellspacing", "cellpadding", "class"}):
            super().handle_starttag("div", [(k, v) for k, v in attrs if k == "class"])
            self.stack[-1]["tag"] = tag
        else:
            super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag in ("i", "table"):
            if self.stack[-1]["tag"] != tag:
                raise ValueError("unexpected label wrapper")
            child = self.stack[-1]
            child["tag"] = "div"
            super().handle_endtag("div")
            child["tag"] = tag
        else:
            super().handle_endtag(tag)


def _label(item, family, em):
    css = item["style"]
    if css.keys() - {"display", "font", "background", "height", "margin-top"}:
        raise ValueError("unsupported baseline label style")
    leaf = item
    if item["children"]:
        leaf, = item["children"]
        if leaf["tag"] not in ("span", "i") or leaf["style"].keys() - {"font", "font-size", "vertical-align"}:
            raise ValueError("unexpected nested label")
    values = run(leaf, family, em)
    if leaf["tag"] == "i":
        values["italic"] = True
    if leaf["tag"] == "span":
        size, face = css["font"].split()
        if face != "sans-serif":
            raise ValueError("nonmatching strut")
        values.update(text_strut_em=px(size), text_shift={"super": 1, "sub": -1}[leaf["style"]["vertical-align"]])
    return leaf["text"], values


def build(path, row, ref, family, em):
    test, control, fuzzy = pair(path, row, ref, em, Lines)
    boxes, plans, probes = [], [], []
    for a, b in zip(test.roots, control.roots, strict=True):
        s, t = a["style"], b["style"]
        if (s.get("display") != "flex" or s.get("align-items") not in ("baseline", "last baseline")
                or t != dict(display="block", font=s["font"], border=s["border"]) or a["separator"] != b["separator"]):
            raise ValueError("incompatible baseline panels")
        box = dict(geometry(s, False), available_width=test.available, children=[])
        cells = []
        for child, atom in zip(a["children"], b["children"], strict=True):
            label, values = _label(child, family, em)
            name, metric = _label(atom, family, em)
            css = dict(atom["style"])
            display = css.pop("display")
            if (css != child["style"] or label != name or values != metric or
                    display not in ("inline-block", "inline-table") or atom.get("separator") and cells):
                raise ValueError("different inline reference")
            box["children"].append(dict(geometry(child["style"]), **values))
            probes.append(dict(metric, measure_text=True, measure_baseline=True))
            cells.append(dict(display=display, style=css, lines=1+name.count("\0")))
        boxes.append(box)
        plans.append(dict(cells=cells, edge=px(t["border"].split()[0]), available=control.available))
    case = dict(kind="reftest", name=path.name, comparison="self-alignment-border-boxes", reference=ref,
                boxes=boxes+probes, expected=plans, inline_offsets=True, pixel_metadata=fuzzy)
    return attach(case, test, control)
