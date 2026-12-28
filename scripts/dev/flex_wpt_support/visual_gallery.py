"""Render an existing visual-review packet as a self-contained gallery."""
import argparse
from base64 import b64encode
from hashlib import sha256
from html import escape
import json
from pathlib import Path

from . import corpus, visual_pixels


def _panel(panel, root, index):
    p = panel["paint"]
    path = (root / p["png"]).resolve()
    if not path.is_relative_to(root.resolve()):
        raise ValueError("image outside review folder")
    image = path.read_bytes()
    _, stream = p["response"].split("|")
    replayed, info = visual_pixels.render(panel["host"], stream)
    if image != replayed or p["sha256"] != info["sha256"]:
        raise ValueError("PNG does not match recorded commands")
    encoded = b64encode(image).decode("ascii")
    gaps = ", ".join(f"{g:.4g}" for g in panel["edge_and_item_gaps"])
    return (f'<figure><a href="data:image/png;base64,{encoded}" download="{index}.png">'
            f'<img src="data:image/png;base64,{encoded}" alt="CGPUI {index}"></a>'
            f'<figcaption>{index} · {p["width"]} × {p["height"]} · {p["padding"]}px 留白<br>'
            f'{panel["axis"]} 轴边缘及项间距：{gaps} px<br>'
            f'SHA-256 {info["sha256"][:16]}…</figcaption></figure>')


def gallery(report, notes=None):
    raw = report.read_bytes()
    packet = json.loads(raw)
    digest = sha256(raw).hexdigest()
    cases = packet["cases"]
    if packet["revision"] != corpus.REV or packet["stable_inputs"] is not True or len(cases) != 16:
        raise ValueError("unverified visual evidence")
    if notes is not None:
        if notes["report_sha256"] != digest or set(notes["observations"]) != {c["file"] for c in cases}:
            raise ValueError("notes must identify every case in this exact packet")
    yield """<!DOCTYPE html><html lang="zh"><meta charset="utf-8"><title>CGPUI · Flex visual</title>
<style>
body{font:16px/1.55 system-ui;margin:2em auto;max-width:1060px;padding:0 16px;background:#f1f5f9;color:#172639}
h1,h2{line-height:1.3}h2{font-size:19px}section{background:white;padding:16px 24px;margin:18px 0}
a{color:#155a77}div{display:flex;gap:20px;flex-wrap:wrap}figure{margin:0;max-width:100%;overflow:auto}
figcaption,small{font:13px/1.6 monospace;color:#526579;overflow-wrap:anywhere}img{display:block}
aside{margin:14px 0 4px;padding:10px;background:#edf7f5;border-left:4px solid #177866}
</style><h1>CGPUI · Flex 视觉复核</h1>
<p>16 项均待人工判定。图像取自原生绘制命令及字形缓存，点击可下载原图。
下划线由适配器根据各自的字体度量绘制。面板分别合成，不含页面其余部分。</p>"""
    yield f'<small>WPT {corpus.REV}<br>JSON SHA-256 {digest}</small>'
    for i, case in enumerate(cases, 1):
        if case["review"]["human_verdict"] is not None or case["status"] != "unsupported":
            raise ValueError("expected a pending review")
        name = escape(case["file"])
        yield (f'<section id="case-{i}"><h2>{i:02} · '
               f'<a href="https://github.com/web-platform-tests/wpt/blob/{corpus.REV}/css/css-flexbox/{name}">'
               f'{name}</a></h2><p>{escape(case["review"]["instructions"])}</p><div>')
        for j, panel in enumerate(case["observations"], 1):
            yield _panel(panel, report.parent, f"{i:02}-{j}")
        yield "</div>"
        if notes is not None:
            yield f'<aside>模型观察：{escape(notes["observations"][case["file"]])}</aside>'
        yield "</section>"
    yield "</html>"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--notes", type=Path)
    args = parser.parse_args()
    notes = json.loads(args.notes.read_bytes()) if args.notes else None
    html = "\n".join(gallery(args.report, notes))
    target = args.report.with_suffix(".observed.html" if notes else ".html")
    with target.open("x", encoding="utf-8") as out:
        out.write(html)
    print(target)


if __name__ == "__main__":
    main()
