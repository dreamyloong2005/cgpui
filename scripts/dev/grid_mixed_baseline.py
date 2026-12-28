"""Measure the mixed Grid panels in Chromium. Diagnostic only; never an acceptance oracle."""
import argparse
from base64 import b64encode
from hashlib import sha256
import html
import json
from pathlib import Path
import re
import subprocess
import tempfile
from urllib.request import urlopen

from grid_wpt_support import corpus, mixed_baseline_proof

FONT = "b719ecb31c5b21fc573c03f6421c74ac63c271a5a3ff841e34f9705fb94b8448"
LINK = '<link rel="stylesheet" type="text/css" href="/fonts/ahem.css">'
SCRIPT = """
window.onload = async () => {
  const rows = [];
  for (const frame of document.querySelectorAll("iframe")) {
    const w = frame.contentWindow, d = frame.contentDocument;
    await d.fonts.ready;
    if (![...d.fonts].some(f => f.family === "Ahem" && f.status === "loaded"))
      throw Error("Ahem was not loaded");
    const targets = d.querySelectorAll(".grid.t2.vl > .hr.lb");
    if (targets.length !== 1) throw Error("unexpected panel");
    const target = targets[0], grid = target.parentElement;
    const g = grid.getBoundingClientRect(), t = target.getBoundingClientRect();
    const css = w.getComputedStyle(target);
    rows.push({
      file: frame.name, viewport: [w.innerWidth, w.innerHeight],
      panel: [g.x, g.y, g.width, g.height], rs: [t.x-g.x, t.y-g.y, t.width, t.height],
      pageY: t.y, inViewport: t.top < w.innerHeight && t.bottom > 0 && t.left < w.innerWidth && t.right > 0,
      mode: css.writingMode, direction: css.direction, alignSelf: css.alignSelf,
      alignContent: css.alignContent, supportsLastContent: w.CSS.supports("align-content", "last baseline")
    });
  }
  document.body.textContent = JSON.stringify(rows);
};
"""


def pages(grid, font):
    if sha256(font).hexdigest() != FONT:
        raise ValueError("not the pinned Ahem font")
    face = "<style>@font-face{font-family:Ahem;src:url(data:font/ttf;base64," + b64encode(font).decode() + ")}</style>"
    result = {}
    for name, digest in mixed_baseline_proof.PIN.items():
        reference = name.replace(".html", "-ref.html")
        a, b = (grid / name).read_bytes(), (grid / reference).read_bytes()
        if sha256(a + b"\0" + b).hexdigest() != digest:
            raise ValueError(f"changed WPT pair: {name}")
        for path, data in ((name, a), (reference, b)):
            source = data.decode()
            if source.count(LINK) != 1:
                raise ValueError("unexpected font import")
            result[path] = source.replace(LINK, face)
    return result


def measure(browser, inputs):
    with tempfile.TemporaryDirectory(prefix="grid-baseline-") as tmp:
        folder = Path(tmp)
        page = folder / "panels.html"
        frames = "".join(f'<iframe name="{html.escape(name)}" width="800" height="600" '
                         f'srcdoc="{html.escape(body)}"></iframe>' for name, body in inputs.items())
        page.write_text("<!DOCTYPE html><body>" + frames + "<script>" + SCRIPT + "</script>", encoding="utf-8")
        run = subprocess.run([str(browser.resolve()), "--headless", "--no-first-run",
                              "--disable-background-networking", "--disable-extensions",
                              f"--user-data-dir={folder / 'profile'}", "--virtual-time-budget=6000",
                              "--dump-dom", page.as_uri()], capture_output=True, check=True, timeout=60)
        body = re.search(r"<body>(\[.*?\])</body>", run.stdout.decode(), re.S)
        if not body:
            raise ValueError("incomplete Chromium geometry probe")
        rows = json.loads(html.unescape(body[1]))
        if [row["file"] for row in rows] != list(inputs) or any(row["viewport"] != [800, 600] for row in rows):
            raise ValueError("missing panel or unexpected viewport")
        return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("browser", type=Path)
    parser.add_argument("--wpt-root", type=Path, default=corpus.CACHE / "upstream")
    parser.add_argument("--ahem", type=Path, help="pinned fonts/Ahem.ttf (otherwise fetched at the WPT revision)")
    args = parser.parse_args()
    if args.ahem:
        font = args.ahem.read_bytes()
    else:
        url = f"https://raw.githubusercontent.com/web-platform-tests/wpt/{corpus.REV}/fonts/Ahem.ttf"
        with urlopen(url, timeout=30) as response:
            font = response.read(65536)
    inputs = pages(args.wpt_root / corpus.GRID, font)
    print(json.dumps(dict(revision=corpus.REV, font_sha256=FONT, panels=measure(args.browser, inputs)), indent=2))


if __name__ == "__main__":
    main()
