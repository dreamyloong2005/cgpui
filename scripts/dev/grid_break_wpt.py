"""Supplemental CSS Break Grid transcriptions. Not a browser run or part of the css-grid gate."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from urllib.request import urlopen
import xml.etree.ElementTree as ET

from grid_wpt_support import corpus
from grid_wpt_support.break_panels import frame
from grid_wpt_support.harness_sources import declarations

REFERENCE = "css/reference/ref-filled-green-100px-square.xht"
REFERENCE_SHA = "b7d98bb3f8b7b70e8f76f0b7e99566bc09ca5e5cbae1cef571d7843be87da4f0"
PIN = {
    1: "9e3f1d357160247b1a92be6d16953d6b17f5fd4dee73a5ab13c6c369bef007ba",
    2: "2de7ddf36ad6f78fbbe74dda424685c14a4207fac938dae26df9bcc2abe94deb",
    3: "5c73cae31bd4b15aa133e1bd327e083ace9df3785ec8c6b6abd51fd0cf724d16",
    4: "1b5cfb823508d723c90d6610d2cc09d11ec813d7457bf21609a0a7356befa0e1",
    5: "c61c3ea212e4ab6384be5eb5813d0765eaea3a456607ac9b758a9ec259020e44",
    6: "22aba0ed7cd17ba7ccc529a22d2d1bb1de3cd75dead02e23b0d609c94a85fd4f",
    7: "dc261fe6c12848b32804253398e0a82c6b4bc856a766e1a5e1dfd1eecc37e010",
    9: "17e27a327e19dd3f782a0d672dcf11f355d437d3bf45dda63ea01a1ee324a52d",
    26: "865f211f42fba9185f1e2b1a0eff287657b7d5e058059348f6912be95e6eef4c",
    28: "590206cf3c7d115655a4f68d3ca15aff8c4011ae4d9cd9670f3c32fb430c8acc",
    29: "b7bc02bdf13744a8f92f38a304b2961ceb79cb7ba51dfa835ed646f76c7744d8",
    32: "92388f3ea98bc522cf97714055f045802205fb027355fe223324be95f089731b",
    33: "56d6ae4b9c2e7a940f0aea76f248d88aee04e045292a73ccd5bc03f84bd273c5",
    34: "41ad5c0d93c79d10e1b658aeb2e08f86fdc675799d8b230e84231eb210bb0744",
    40: "bcc8f074bc30e30c6bc718d7bf94a4430eeb2adb9d6c3795fd785fa502790d7e",
    42: "9ed37f92e418fab1c81d8383633d26f0e007fd77ea6637b469ffd57a9ca44a00",
    44: "6efc16b29a7b159c32bd0f5f036dc75bd35a82c154924ab1cd13049d6e495fc8",
    45: "fd2fdad788434b16143f57fe1617a54516ced82a541bea4192e55cf7c6040a17",
    46: "54fc9a7a5cbdd2a8d2f0d0eb86f18f4eab7dfd824f98764871ad62f8f355b738",
    47: "58cf8462bd7f1449cdf91f49cce13b710f10e9e7db119376480351e5d65c8ad3",
    48: "d085225d6b922dda71751d92fdeb2bde5f269b69b85c9e0f76c69cf0928fb23f",
}


def verify(data, digest, name):
    if sha256(data).hexdigest() != digest:
        raise ValueError(f"WPT digest mismatch: {name} (use the pinned LF source)")
    return data.decode()


def source(path, digest, root, fixtures=None):
    local = fixtures / Path(path).name if fixtures else (root or corpus.CACHE / "upstream") / path
    if root or fixtures or local.exists():
        data = local.read_bytes()
    else:
        url = f"https://raw.githubusercontent.com/web-platform-tests/wpt/{corpus.REV}/{path}"
        with urlopen(url, timeout=30) as response:
            data = response.read(65536)
    return verify(data, digest, path)


def check_reference(root):
    reference = ET.fromstring(source(REFERENCE, REFERENCE_SHA, root))
    css = reference.findtext(".//{*}style").strip()
    if declarations(css.removeprefix("div").strip()[1:-1]) != {
            "background-color": "green", "height": "100px", "width": "100px"}:
        raise ValueError("unexpected WPT reference")


def panels(root, fixtures):
    check_reference(root)
    return {n: frame(source(f"css/css-break/grid/grid-item-fragmentation-{n:03}.html", digest, root, fixtures))
            for n, digest in PIN.items()}


def native(test="grid_fragment_wpt_test", key="CGPUI_GRID_BREAK_RESULT"):
    command = (["pwsh", "-NoProfile", "-File", "scripts/dev/test.ps1"]
               if os.name == "nt" else ["bash", "scripts/dev/test.sh"])
    with tempfile.TemporaryDirectory(prefix="grid-break-") as folder:
        result = Path(folder) / "result.json"
        env = {**os.environ, key: str(result)}
        subprocess.run(command + ["-p", "tests/ui", test], check=True,
                       cwd=corpus.ROOT, env=env, stdout=sys.stderr)
        return json.loads(result.read_text(encoding="utf-8"))


def index(rows, pins=None):
    pins = PIN if pins is None else pins
    if not isinstance(rows, list) or not all(isinstance(r, dict) and type(r.get("id")) is int for r in rows):
        raise ValueError("invalid CSS Break case list")
    indexed = {row["id"]: row for row in rows}
    if len(rows) != len(pins) or indexed.keys() != pins.keys():
        raise ValueError("missing, duplicate or unexpected CSS Break results")
    return indexed


def compare(panel, row):
    columns, lines, masks, fragments = panel
    if (type(row.get("columns")) is not int or row["columns"] != columns or
            row.get("forced") != lines or not all(type(n) is int for n in row["forced"])):
        raise ValueError(f"expected {columns} columns and forced row boundaries {lines}")
    width = 100 // columns
    rects = masks.copy()
    if not isinstance(row.get("rects"), list):
        raise ValueError("missing fragment list")
    for rect in row["rects"]:
        if (not isinstance(rect, list) or len(rect) != 5 or
                not all(type(v) in (int, float) and 0 <= v <= 100 and v == int(v) for v in rect)):
            raise ValueError(f"expected integer pixel rectangle: {rect}")
        col, x, y, w, h = map(int, rect)
        if not (0 <= col < columns and 0 <= x < x + w <= width and 0 <= y < y + h <= 100):
            raise ValueError(f"invalid fragment or column overflow: {rect}")
        rects.append([col * width + x, y, w, h])
    # Count the union, not the sum: overlapping fills must not hide a hole.
    green = {(x, y) for l, t, w, h in rects for x in range(l, l + w) for y in range(t, t + h)}
    missing = 10000 - len(green)
    # Even a perfect green square can hide duplicate paint, an item that
    # covers an absolute mask or adjacent peers merged into a single box.
    if not missing:
        if sum(w * h for _, _, w, h in rects) != len(green):
            raise ValueError("overlapping green fragments or masks")
        if sorted(row["rects"]) != sorted(fragments):
            raise ValueError(f"expected native fragments {fragments}")
    return missing


def run(description, pins, load, measure, check):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument("--wpt-root", type=Path, help="read only local WPT sources (no downloads)")
    parser.add_argument("--fixtures", type=Path, help="override the local css/css-break/grid directory")
    args = parser.parse_args()
    inputs = load(args.wpt_root, args.fixtures)
    rows = index(measure(), pins)
    for n, row in rows.items():
        try:
            row["differing_pixels"] = check(inputs[n], row)
        except ValueError as error:
            row["error"] = str(error)
    passed = all(row.get("differing_pixels") == 0 and "error" not in row for row in rows.values())
    print(json.dumps(dict(revision=corpus.REV, supplemental=True, passed=passed, cases=list(rows.values())), indent=2))
    return 0 if passed else 1


def main():
    return run(__doc__, PIN, panels, native, compare)


if __name__ == "__main__":
    raise SystemExit(main())
