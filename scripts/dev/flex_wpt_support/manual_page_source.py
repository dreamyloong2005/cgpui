"""Read only the paged manuals' inert headings, containers, items and print rules."""
import re

from .position_source import declarations


def _words(text):
    if not re.fullmatch(r"[A-Za-z.,\s]*", text):
        raise ValueError("unexpected page text")
    return " ".join(text.split())


def markup(path):
    source = path.read_text(encoding="utf-8-sig")
    if "<script" in source or source.count("<style>") != 1:
        raise ValueError("unexpected active paged source")
    _, rest = source.split("<style>")
    css, body = rest.split("</style>")
    base, print_rules = re.split(r"@media (?:projection, )?print\s*\{", css)
    if not print_rules.rstrip().endswith("}"):
        raise ValueError("missing print rules")
    rules = (base, print_rules.rstrip()[:-1])
    if body.strip().startswith("<h4>"):
        doc = re.fullmatch(r"\s*<h4>([^<]+)</h4>\s*<div>(.+)</div>\s*(?:<h1>([^<]+)</h1>)?\s*", body, re.S)
        if not doc:
            raise ValueError("unexpected page document")
        head, items, tail = doc.groups()
        tag, host = "p", "div"
    else:
        head, items, tail = "", body, ""
        tag, host = "div", "body"
    tokens = []
    items = items.strip()
    while items:
        match = re.match(fr'<{tag}( id="test")?>([^<]*)</{tag}>\s*', items)
        if not match:
            raise ValueError("unexpected paged item")
        tokens.append(dict(tag=tag, text=_words(match[2]), target=bool(match[1])))
        items = items[match.end():]
    if not tokens or (not head and len(tokens) != 2):
        raise ValueError("unexpected page items")
    return _words(head), [dict(tag=host, text=""), *tokens], _words(tail or ""), rules


def _match(key, nodes, i):
    if key == "*":
        return True
    if key in ("div", "body", "p"):
        return nodes[i]["tag"] == key
    if key in ("p:first-child", "p:last-child"):
        return nodes[i]["tag"] == "p" and i == (1 if key == "p:first-child" else len(nodes)-1)
    if key in ("p+p", "div+div"):
        return i > 1 and nodes[i]["tag"] == key.split("+")[0]
    if key == "#test":
        return nodes[i].get("target")
    if key in ("#test+p", "#test~p"):
        return i > 1 and any(n["target"] for n in nodes[1 if "~" in key else i-1:i])
    raise ValueError("unexpected paged selector: " + key)


def styles(nodes, rules, em):
    cascade = []
    for css in rules:
        while css.strip():
            match = re.match(r"\s*([^{}]+)\{([^{}]*)\}", css)
            if not match:
                raise ValueError("unexpected paged rule")
            body = re.sub(r"(\d+)em\b", lambda m: str(int(m[1])*em) + "px", match[2])
            for key in map(str.strip, match[1].split(",")):
                rank = (key.count("#"), key.count(":"), key.count("p") + key.count("div") + key.count("body"))
                cascade.append((rank, key, dict(declarations(body))))
            css = css[match.end():]
    cascade.sort(key=lambda rule: rule[0])
    for i in range(len(nodes)):
        props = {}
        for _, key, values in cascade:
            if _match(key, nodes, i):
                props.update(values)
        if props.pop("widows") != "1" or props.pop("orphans") != "1":
            raise ValueError("unsupported widow or orphan rule")
        yield props
