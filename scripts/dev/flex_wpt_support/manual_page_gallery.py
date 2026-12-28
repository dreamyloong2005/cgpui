"""Re-render the packet and assemble a screen/print review gallery."""
import argparse
from hashlib import sha256
from html import escape
import json
from pathlib import Path

from . import corpus, manual_page_case, manual_page_pixels


def gallery(raw):
    packet = json.loads(raw)
    if packet["revision"] != corpus.REV or not packet["stable_inputs"] or len(packet["cases"]) != 13:
        raise ValueError("incomplete paged review")
    yield """<!doctype html><html lang="zh"><meta charset="utf-8"><title>CGPUI · Flex 手动分页复核</title>
<style>
body{font:16px/1.5 system-ui;margin:2em auto;max-width:1300px;padding:0 12px;color:#153045;background:#eef3f7}
h2{font-size:18px}section{background:white;border-radius:10px;padding:16px 24px;margin:16px 0}
div{display:flex;gap:12px;flex-wrap:wrap}figure{flex:1 1 290px;margin:0}img{width:100%;border:1px solid #cad8e3}
small{color:#567;font:13px/1.4 monospace;overflow-wrap:anywhere}a{color:#165876}
</style><h1>CGPUI · Flex 手动分页复核</h1>
<p>13 项均待人工判定。每项先展示屏幕模式，再展示全部打印页。点击图像下载原图。
打印区为横向 Letter 的 864 × 576 CSS 像素。红色像素仅统计纯红，不作为自动判定。</p>
<p>面板使用原生布局、分页裁切和字形缓存，适配器处理媒体规则、标题及断页传播。
这是打印模式的原生复核图，不是浏览器打印预览。标题里出现的 fail 是原文说明，与下方标记分开核对。</p>"""
    yield f'<small>WPT {corpus.REV} · JSON SHA-256 {sha256(raw).hexdigest()}</small>'
    for index, case in enumerate(packet["cases"], 1):
        if case["review"]["human_verdict"] is not None or case["status"] != "unsupported":
            raise ValueError("expected a pending review")
        name = escape(case["file"])
        yield (f'<section id="case-{index}"><h2>{index:02} · '
               f'<a href="https://github.com/web-platform-tests/wpt/blob/{corpus.REV}/css/css-flexbox/{name}">'
               f'{name}</a></h2><p>{escape(case["review"]["instructions"])}</p><div>')
        for version, mode in zip(case["versions"], ("screen", "print"), strict=True):
            if version["media"] != mode or version["request"] != manual_page_case.request(version):
                raise ValueError("altered page request")
            replay = manual_page_pixels.decode(version, version["response"])
            if any(replay[k] != version[k] for k in replay):
                raise ValueError("page does not match native capture")
            for j, page in enumerate(replay["pages"], 1):
                label = "屏幕" if mode == "screen" else f"打印 · 第 {j} 页"
                uri = "data:image/png;base64," + page["png"]
                yield (f'<figure><figcaption>{label} · 纯红 {page["red_pixels"]} px</figcaption>'
                       f'<a download="{index:02}-{mode}-{j}.png" href="{uri}"><img alt="{label}" src="{uri}"></a>'
                       f'<small>连续内容 y = {page["start"]} … {page["end"]} px</small></figure>')
        yield "</div></section>"
    yield "</html>"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    args = parser.parse_args()
    html = "\n".join(gallery(args.report.read_bytes()))
    target = args.report.with_suffix(".html")
    with target.open("x", encoding="utf-8") as out:
        out.write(html)
    print(target)


if __name__ == "__main__":
    main()
