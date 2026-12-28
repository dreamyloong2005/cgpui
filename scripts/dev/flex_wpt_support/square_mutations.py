"""Verified initial state and CSSOM mutations for solid diagrams."""
from copy import deepcopy
import re

from .geometry_changes import changed
from . import square_events, square_clone, square_glyphs


def _by_id(nodes, name):
    target, = [n for n in nodes if n["attrs"].get("id") == name]
    return target


def snapshots(script, nodes, waiting=False):
    css = re.sub(r"/\*.*?\*/|//[^\r\n]*", " ", script, flags=re.S).strip()
    ready = re.fullmatch(r"(?:window\.)?onload\s*=\s*function\s*\(\s*\)\s*\{(.*)\}\s*;?", css, re.S)
    if ready and not waiting:
        css = ready[1].strip()
    if waiting and "cloneNode" in css:
        return square_clone.append_clone(css, nodes)
    if waiting:
        load = re.fullmatch(r"window\.onload\s*=\s*\((?:event)?\)\s*=>\s*\{(.*)\}\s*;?", css, re.S)
        if not load:
            raise ValueError("unrecognized reftest readiness handler")
        check = re.fullmatch(r"""(.*?)document\.documentElement\.classList\.remove\(["']reftest-wait["']\)\s*;?""",
                             load[1].strip(), re.S)
        if not check:
            raise ValueError("missing reftest completion")
        css = check[1].strip()
        if ".classList.add(" in css:
            return square_glyphs.add_class(css, nodes)
    if "style.top" in css and "flex.offsetWidth" in css:
        return square_events.positioned(css, nodes)
    if css == "document.body.offsetTop;":
        images = [i for i, n in enumerate(nodes) if n["tag"] == "img"]
        if len(images) != 1:
            raise ValueError("expected one pending image at layout flush")
        before = deepcopy(nodes)
        before[images[0]]["image"] = dict(pending_image=True)
        return [before, nodes]
    twice = re.fullmatch(
        r"""document\.body\.offsetTop;\s*(\w+)\.style\.(width|height)\s*=\s*['"](\d+px)['"];\s*"""
        r"""document\.body\.offsetTop;\s*\1\.style\.(width|height)\s*=\s*['"](\d+px)['"]\s*;?""", css)
    if twice:
        name, a, x, b, y = twice.groups()
        middle = deepcopy(nodes)
        _by_id(middle, name)["style_changes"] = [[a, x]]
        final = deepcopy(middle)
        _by_id(final, name)["style_changes"].append([b, y])
        return [nodes, middle, final]
    # Preserve both intermediate declarations and the original element identity.
    resize = re.fullmatch(
        r"""(\w+)\.style\.(width|height)\s*=\s*["'](\d+px)["'];\s*\1\.offsetTop;\s*"""
        r"""\1\.style\.(?:removeProperty\(["']\2["']\)|\2\s*=\s*["'](auto)["']);\s*\1\.offsetTop;?""", css)
    if resize:
        name, prop, value, override = resize.groups()
        after = deepcopy(nodes)
        target = _by_id(after, name)
        if override:
            target["style_changes"] = [[prop, override]]
        elif prop in target["attrs"].get("style", ""):
            raise ValueError("removing original size override")
        middle = deepcopy(nodes)
        _by_id(middle, name)["style_changes"] = [[prop, value]]
        return [nodes, middle, after]
    named = re.fullmatch(
        r"""(?:(?:var|let|const)\s+(\w+)\s*=\s*document\.getElementById\(["']([\w-]+)["']\);\s*)?"""
        r"""(document\.body|document\.documentElement|\w+)\.offset(?:Top|Left|Width|Height);\s*"""
        r"""(\w+)\.style\.(width|height|inlineSize|blockSize)\s*=\s*["'](\d+px)["']\s*;?""", css)
    if named:
        variable, element, flush, subject, prop, value = named.groups()
        if variable and variable != subject or flush not in (subject, "document.body", "document.documentElement"):
            raise ValueError("ambiguous CSSOM target")
        after = deepcopy(nodes)
        _by_id(after, element or subject)["style_changes"] = [[prop.replace("Size", "-size"), value]]
        return [nodes, after]
    update = re.fullmatch(
        r"""document\.(?:documentElement|body)\.offset(?:Top|Left|Width|Height);\s*"""
        r"""document\.getElementById\(["']([\w-]+)["']\)\.style\.(inlineSize|blockSize|width|height)"""
        r"""\s*=\s*["'](\d+px)["']\s*;?""", css)
    if update:
        name, prop, value = update.groups()
        after = deepcopy(nodes)
        _by_id(after, name)["style_changes"] = [[prop.replace("Size", "-size"), value]]
        return [nodes, after]
    if not re.search(r"\.offset(?:Top|Left|Width|Height)\b", css):
        raise ValueError("mutation without verified initial flush")
    _, after, before = changed(css + "\ncheckLayout('div');", nodes)
    return [before, after]
