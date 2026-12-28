"""Check native grid geometry against a locally installed Chromium, offline."""
import argparse
import html
import json
import os
from pathlib import Path
import random
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
WRITING = ("horizontal-tb", "vertical-lr", "vertical-rl", "sideways-lr", "sideways-rl")


# Child records: column line, span, row line, span, order.
def cases():
    rng = random.Random(23)
    for index in range(512):
        children = []
        for _ in range(8):
            line = lambda: rng.choice([0, 0, 0, 0, 1, 2, 4, -2, -6])
            children.append([line(), rng.randint(1, 3), line(), rng.randint(1, 3),
                             rng.randint(-1, 1)])
        yield [index % 4, (index // 4) % 2, (index // 8) % 4,
               (index // 32) % 4, children]


SCRIPT = """
const results = [];
const flow = ["row", "row dense", "column", "column dense"];
const align = ["start", "center", "end", "space-evenly"];
const cols = ["repeat(4, 30px)", "40px 1fr minmax(32px, 2fr) 10%",
              "repeat(4, minmax(10px, 1fr))", "30px 20px 25px 35px"];
for (const [writing, mode, rtl, template, dist, children] of cases) {
  const box = document.createElement('div');
  box.style.cssText = "display:grid;width:280px;height:220px;gap:4px 6px;" +
      "grid-template-rows:repeat(4, 30px);grid-auto-columns:16px 22px;" +
      "grid-auto-rows:12px 18px;";
  box.style.writingMode = writing;
  if (box.style.writingMode !== writing) throw new Error("unsupported writing-mode: " + writing);
  box.style.gridAutoFlow = flow[mode];
  box.style.direction = rtl ? "rtl" : "ltr";
  box.style.gridTemplateColumns = cols[template];
  box.style.justifyContent = box.style.alignContent = align[dist];
  for (const [x, w, y, h, order] of children) {
    const item = document.createElement("div");
    item.style.gridColumn = (x || "auto") + " / span " + w;
    item.style.gridRow = (y || "auto") + " / span " + h;
    item.style.order = order;
    box.append(item);
  }
  document.body.append(box);
  const measure = scale => {
    const b = box.getBoundingClientRect();
    return Array.from(box.children, item => {
      const r = item.getBoundingClientRect();
      return [(r.x-b.x)/scale, (r.y-b.y)/scale, r.width/scale, r.height/scale];
    });
  };
  const native = measure(1);
  box.style.cssText = box.style.cssText.replace(/([0-9]+)px/g, (_, n) => n*64 + "px");
  results.push(measure(64).map((r, i) => [...r, ...native[i]]));
  box.remove();
}
document.body.textContent = JSON.stringify(results);
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("browser", type=Path, help="Chromium-compatible executable")
    args = parser.parse_args()
    # Repeat identical seeded placements in every mode. The browser
    # and the native implementation independently map logical axes.
    inputs = [[writing, *case] for writing in WRITING for case in cases()]
    build = ROOT / "build"
    build.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=build, prefix="grid-reference-") as tmp:
        folder = Path(tmp)
        page = folder / "reference.html"
        page.write_text("<!doctype html><body><script>const cases=" +
                        json.dumps(inputs) + ";\n" + SCRIPT + "</script>", encoding="utf-8")
        run = subprocess.run([str(args.browser.resolve()), "--headless", "--no-first-run",
                              "--disable-background-networking", "--disable-extensions",
                              f"--user-data-dir={folder / 'profile'}", "--dump-dom", page.as_uri()],
                             capture_output=True, check=True, timeout=60)
        body = re.search(r"<body>(.*?)</body>", run.stdout.decode(), re.S)
        outputs = json.loads(html.unescape(body[1]))
        data = folder / "cases.txt"
        with data.open("w", encoding="ascii") as f:
            for (*options, children), rects in zip(inputs, outputs, strict=True):
                print(*options, file=f)
                for child, rect in zip(children, rects, strict=True):
                    print(*child, *rect, file=f)
        report = folder / "report.txt"
        command = (["pwsh", "-NoProfile", "-File", "scripts/dev/test.ps1"]
                   if os.name == "nt" else ["bash", "scripts/dev/test.sh"])
        print(f"Comparing {len(inputs)} grids, {sum(map(len, outputs))} rectangles", flush=True)
        status = subprocess.call(command + ["-p", "tests/ui", "grid_reference_test"],
                                 cwd=ROOT, env={**os.environ, "CGPUI_GRID_REFERENCE": str(data)})
        if not report.exists():
            raise RuntimeError("native test did not consume the reference")
        print(report.read_text(encoding="ascii"))
        return status


if __name__ == "__main__":
    raise SystemExit(main())
