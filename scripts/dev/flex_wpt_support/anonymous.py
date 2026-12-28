"""Compare collapsed anonymous text and actual line breaks after live edits."""
import math
import re
from urllib.parse import urljoin

_PREFIX = r'<!DOCTYPE html>\s*<meta charset="utf-8">\s*<title>[^<]+</title>\s*(?:<link rel="(?:author|help)" [^>]+>\s*)*'
_PAGE = re.compile(_PREFIX + r'<link rel="match" href="([^"]+)">\s*'
                   r'(<style>\.abs \{ position:absolute \}</style>)?\s*<p>([^<]*)</p>\s*'
                   r'<div style="display:flex(;flex-direction:column)?">([A-Za-z ]+)'
                   r'((?:<span (?:id|style|class)="[^"]+"></span>)+)([A-Za-z ]+)</div>'
                   r'\s*(?:<script>([^<]+)</script>)?\s*')
_CONTROL = re.compile(_PREFIX + r'<p>([^<]*)</p>\s*([A-Za-z ]+(?:<br>\s*[A-Za-z ]+)?)\s*')


def parse(page, control, url, ref):
    m = _PAGE.fullmatch(page)
    target = _CONTROL.fullmatch(control)
    if not m or not target or urljoin(url, m[1]) != ref or m[3] != target[1]:
        raise ValueError("unexpected anonymous text document")
    expected = [" ".join(run.split()) for run in target[2].split("<br>")]
    initial, subject = [], None
    for key, value in re.findall(r'<span (\w+)="([^"]+)">', m[6]):
        if key == "class" and value == "abs" and m[2] or key == "style" and value == "position:absolute":
            initial.append("A")
        elif key == "style" and value == "display:none":
            initial.append("H")
        elif key == "id" and subject is None and re.fullmatch("[a-zA-Z]+", value):
            subject = value
            initial.append("S")
        else:
            raise ValueError("unsupported intervening span")
    js = " ".join((m[8] or "").split())
    action = "static"
    if subject:
        flush = "document.body.offsetTop;"
        if js == f"{flush} {subject}.remove();":
            action = "remove"
        elif js == f'{flush} {subject}.style.display = "none";':
            action = "hide"
        elif js == (f'{subject}.style.display = "none"; {flush} {subject}.style.position = "absolute"; '
                    f'{subject}.style.display = "inline";'):
            action = "reveal"
        else:
            raise ValueError("unsupported span mutation")
    elif js:
        raise ValueError("mutation without target")
    return dict(kind="runs", name=url, comparison="native-anonymous-text-lines", reference=ref,
                expected=expected, action=action, spans="".join(initial), column=bool(m[4]), text=[m[5], m[7]])


def collect(path, row):
    if row["type"] != "reftest" or len(row["references"]) != 1:
        return []
    ref, relation = row["references"][0]
    if relation != "==" or ref not in ("/css/reference/pass_if_two_words.html",
                                        "/css/css-flexbox/anonymous-flex-item-split-ref.html"):
        return []
    try:
        target = path.parents[2] / ref[1:]
        return [parse(path.read_text(encoding="utf-8"), target.read_text(encoding="utf-8"),
                      "/css/css-flexbox/" + path.name, ref)]
    except (OSError, ValueError) as error:
        return [dict(kind="unsupported", name=path.name, reason=str(error))]


def request(case):
    runs = [run.encode("ascii").hex() for run in case["text"]]
    return " ".join(["runs", str(int(case["column"])), case["action"], case["spans"], *runs])


def compare(case, answer):
    lines, bounds = [], []
    for record in answer.strip().split(";"):
        raw, *fields = record.split()
        rect = list(map(float, fields))
        if len(rect) != 4 or not all(map(math.isfinite, rect)) or min(rect[2:]) <= 0:
            raise ValueError("missing text geometry")
        lines.append(bytes.fromhex(raw).decode("ascii"))
        bounds.append(rect)
    y = 0
    ok = lines == case["expected"]
    for left, top, width, height in bounds:
        ok &= abs(left) < .01 and abs(y - top) < .01
        y = top + height
    return dict(status="passed" if ok else "failed", actual=lines, bounds=bounds)
