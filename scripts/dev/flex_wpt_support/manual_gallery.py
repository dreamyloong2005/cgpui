"""Verify the captured manual packet before writing an offline timeline viewer."""
import argparse
from hashlib import sha256
from html import escape
import json
from pathlib import Path

from . import corpus, manual_player, manual_trace


def verify(case, images):
    if (case["review"]["human_verdict"] is not None or case["status"] != "unsupported" or
            case["request"] != manual_trace.request(case)):
        raise ValueError("not an unmodified pending capture")
    frames = case["frames"]
    times = manual_trace.times(case)
    loop = case["property"] == "height"
    if not loop:
        times = [-1, *times, case["duration"] + 1]
    if times != [f["time"] for f in frames]:
        raise ValueError("missing native frame")
    result = []
    for f in frames:
        stream = case["commands"][f["paint"]]
        png, info = manual_trace._render(tuple(f["rects"][0]), stream)
        if info["sha256"] != f["png"] or images[f["png"]] != png:
            raise ValueError("manual image does not replay")
        # The PNG includes space for overhang. Only the flex container
        # (not that space or the animated child alone) triggers :hover.
        hit = [info["padding"], info["padding"], *f["rects"][0][2:]]
        result.append(dict(time=f["time"], sample=f["sample"], bounds=f["rects"][case["target"]],
                           hit=hit, png=f["png"]))
    return dict(loop=loop, frames=result)


def gallery(raw):
    packet = json.loads(raw)
    if packet["revision"] != corpus.REV or not packet["stable_inputs"] or len(packet["cases"]) != 8:
        raise ValueError("expected a complete stable capture")
    yield manual_player.PAGE
    yield f'<small>WPT {corpus.REV} · JSON SHA-256 {sha256(raw).hexdigest()}</small>'
    playback = dict(cases=[], images=packet["images"])
    for i, c in enumerate(packet["cases"], 1):
        playback["cases"].append(verify(c, packet["images"]))
        name = escape(c["file"])
        yield (f'<section id="case-{i}"><h2>{i:02} · '
               f'<a href="https://github.com/web-platform-tests/wpt/blob/{corpus.REV}/css/css-flexbox/{name}">'
               f'{name}</a></h2><p>{escape(c["review"]["instructions"])}</p>'
               f'<small>CGPUI · {escape(c["property"])} · {c["duration"]}ms</small>'
               f'<div><span class="panel"><img alt="CGPUI {i}">'
               '<span class="hit" aria-hidden="true"></span></span></div><output></output>'
               f'<input type="range" min="0" step="1" aria-label="第 {i} 项采样帧">'
               '<button>重播</button><button>暂停</button><button>上一帧</button>'
               '<button>下一帧</button><button>初始状态</button>')
        if "controls" in c:
            controls = escape(c["controls"])
            yield ('<p>上游静态对照 · 左为第一组，右为第二组</p><div>'
                   f'<iframe title="对照 {i}" sandbox width="800" height="200" srcdoc="{controls}"></iframe></div>')
        yield "</section>"
    payload = json.dumps(playback).replace("<", "\\u003c")
    yield f'<script id="capture" type="application/json">{payload}</script>'
    yield manual_player.SCRIPT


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
