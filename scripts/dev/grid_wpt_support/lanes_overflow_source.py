"""Inert reader for reviewed overlay-scrollbar snapshots and CSSOM scrolls."""
from hashlib import sha256
import re

from .reftest_header import DiagramFixture, stylesheet

PREFIX = "grid-lanes/overflow/grid-lanes-overflow-"
PATH = re.compile(PREFIX+r"(?:modes-001|reverse-(?:00[1-5]|baseline-00[12])\.tentative)\.html")
PINS = {
    "reverse-001.tentative.html": "bc8352a4c5d8fe72a6c058ce3a02df7028cacdd0844a9a0a8dedcfc7c0ed2756",
    "reverse-001-ref.html": "d38f689ef0e804ee09cc72cdf41a99b067f939a1291fce859b084d1d434513dc",
    "reverse-002.tentative.html": "d0831cdeed95bad42d04d6d1c5f17a3699778c5d565fa75bfcb7ab0488b9de4d",
    "reverse-002-ref.html": "07cbd826365798fced4149707ee6540c50bd54e39815aeee65d49470a4d8ed33",
    "reverse-004.tentative.html": "dfd7f2ee7d6f3ea0ce1e99ff4cca2fb174244ed9af73fa144c378faca9048947",
    "reverse-004-ref.html": "e515a82e854a6374263a4990d36ae3a0cfce8f0c57fc4483f530b4a3e57833df",
    "reverse-005.tentative.html": "11739d613dd2bd7ae090a8089b4dccd6043cf8824077fba548742b8a5a4f59c3",
    "reverse-005-ref.html": "731319576a38540b0de32a497556dcece97e2e805c089a85c8feeab085533e56",
    "reverse-baseline-001.tentative.html": "3d40666958b0662249ca7f11a2ebb1a35f7b88a1de12c097771e2185929005cf",
    "reverse-baseline-001-ref.html": "f3144da1391857f4b19a61b1aef3b16e9e422f8bf0665ae4468e2f6e98e30703",
    "reverse-baseline-002.tentative.html": "58041495a90da456e9e77d7a84b17eec8ac2a3b142368e56acb2075dc5d79bec",
    "reverse-baseline-002-ref.html": "f60136d00d2778c777b00f811413ec0e98d912e581e65494441278932e8499ac",
}
SCROLL = re.compile(r"document\.getElementById\('([-\w]+)'\)\.scroll"
                    r"(?:To\((\d+), (\d+)\)|(Top|Left) = (\d+));")


class Wait(DiagramFixture):
    def handle_starttag(self, tag, attrs):
        if tag == "script" and dict(attrs).get("src") in ("/common/reftest-wait.js",
                                                          "/dom/events/scrolling/scroll_support.js"):
            attrs = []
        super().handle_starttag(tag, attrs)


def attach(nodes, script):
    script = re.sub(r"//[^\n]*", "", script)
    actions, marker, wait = script.partition("document.documentElement.addEventListener")
    if (not marker or SCROLL.sub("", actions).strip() or "ensureOverlayScrollbarVisible" not in wait or
            "takeScreenshot();" not in wait or "getElementById" in wait):
        raise ValueError("unexpected scrolling script")
    for name, x, y, axis, value in SCROLL.findall(actions):
        matches = [n for n in nodes if n["attrs"].get("id") == name]
        if len(matches) != 1 or matches[0]["parent"] != -1 or "scroll" in matches[0]:
            raise ValueError("ambiguous scroll target")
        if axis:
            x, y = (value, 0) if axis == "Left" else (0, value)
        matches[0]["scroll"] = (int(x), int(y))


def source(path, grid):
    key = path.relative_to(grid).as_posix().removeprefix(PREFIX)
    if PINS.get(key) != sha256(path.read_bytes()).hexdigest():
        raise ValueError("unreviewed scrollbar snapshot script")
    f = Wait(path, grid)
    if (f.stack or f.special or f.loose_text or len(f.scripts) != 1 or
            f.document_attrs != {"html": {"class": "reftest-wait"}, "body": {}}):
        raise ValueError("unexpected scrollbar snapshot document")
    attach(f.nodes, f.scripts[0])
    return dict(selector="*", css=stylesheet(f.css), nodes=f.nodes, images={}, check_wrapper=True)
