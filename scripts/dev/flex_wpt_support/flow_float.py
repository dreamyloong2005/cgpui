"""Read float and BFC examples. CSS and text form inputs; controls stay separate."""
import re

from .position_style import px
from .reference_alignment_source import geometry, run
from .reference_classic_blank import _blank
from .reference_classic_source import Classic
from .reference_labels import defaults
from .reference_source import local_pair
from . import floats_ink_control, flow_float_paint

TARGET = re.compile(r"(?:flexbox_(?:block|inline-float|fbfc2?|flex-formatting-interop|box-clear|item-clear)"
                    r"|flexible-box-float)\.html")


def _body(doc, *items):
    return dict(block_host=True, flow_root=True, width=doc.available, children=list(items))


def _empty(path, row, ref, face, em):
    doc = _blank(path, row, ref, em)
    root, = doc.roots
    css = root["style"]
    floated = css.get("float") == "left"
    if (not root["text"] or root["children"] or css["background"] != "red" or
            css["display"] != ("inline-flex" if floated else "flex") or px(css["margin-top"]) >= 0 or
            css.keys() - {"display", "float", "background", "margin-top"}):
        raise ValueError("unexpected negative-margin panel")
    label = run(root, face, em)
    box = dict(geometry(css), flex=True, style="display:" + css["display"], float_left=floated,
               children=[dict(label, text_anonymous=True)])
    return dict(kind="flows", comparison="float-viewport", expected=[], floated=floated,
                **floats_ink_control.context(doc, None),
                boxes=[_body(doc, box), dict(label, measure_text=True, text_label=True)])


def _context(test, control, face, em):
    a, flex = test.roots
    child, = flex["children"]
    b, block = control.roots
    line, = block["children"]
    if (a["style"] != b["style"] or a["style"].get("float") != "left" or
            a["style"].keys() - {"width", "background", "float", "padding", "margin"} or
            any(n["children"] for n in (a, b, line, child)) or flex["style"]["display"] != "flex" or
            flex["style"].get("clear") not in (None, "both") or child["style"].get("clear") not in (None, "both") or
            any(x["style"].get("background") != y["style"].get("background") or x.get("text") != y.get("text")
                for x, y in ((a, b), (flex, block), (child, line)))):
        raise ValueError("different float, text or background")
    first, second = (run(n, face, em) for n in (a, child))
    floated = dict(geometry(a["style"]), float_left=True, **first)
    item = dict(geometry(child["style"]), clear_both="clear" in child["style"], **second)
    host = dict(geometry(flex["style"]), flex=True, clear_both="clear" in flex["style"], children=[item])
    styles = dict(width=control.available, floats=b["style"], block=block["style"], line=line["style"])
    return dict(kind="flows", comparison="float-context", expected=styles,
                **floats_ink_control.context(test, control),
                boxes=[_body(test, floated, host), dict(first, measure_text=True), dict(second, measure_text=True)])


def collect(path, row, browser):
    if not TARGET.fullmatch(path.name) or path.parent.name != "css-flexbox":
        return []
    try:
        (ref, relation), = row["references"]
        if relation != "==":
            raise ValueError("unexpected inequality")
        face, em = defaults(browser)
        if ref == "/css/reference/blank.html":
            case = _empty(path, row, ref, face, em)
        elif path.name == "flexible-box-float.html":
            case = flow_float_paint.read(path, row, ref, face, em)
        else:
            test, control = local_pair(path, row, ref, Classic)
            for doc in (test, control):
                doc.resolve(em)
                if doc.prose or doc.caption or doc.cleared:
                    raise ValueError("unexpected extra flow")
            case = _context(test, control, face, em)
        return [dict(name=path.name, reference=ref, **case)]
    except (ValueError, TypeError, KeyError, IndexError, OSError) as error:
        return [dict(kind="unsupported", name=path.name, reason="float: " + str(error))]
