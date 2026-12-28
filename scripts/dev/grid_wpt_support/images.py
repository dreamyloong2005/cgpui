"""Load only verified WPT PNGs; never send image URLs or data to Chromium."""
from functools import lru_cache
import hashlib
import re
import subprocess
from urllib.parse import urljoin, urlsplit

from . import corpus, external_assets, generated_images

# Restrict CSS replacement to a single plain URL. The cascade carries a
# non-fetchable marker rather than a local URL, scoped to this fixture.
CONTENT = re.compile(r"""(\bcontent\s*:\s*)url\(\s*['"]?([./\w-]+\.png)['"]?\s*\)""", re.I)
BACKGROUND = re.compile(r"""(\bbackground-image\s*:\s*)url\(\s*['"]?([./\w-]+\.png)['"]?\s*\)""", re.I)


@lru_cache(maxsize=128)
def _read(root, name):
    from . import png
    # Incomplete relative URLs occur in upstream fixtures. Reject missing
    # paths before cat-file, but never trust worktree bytes in lieu of Git.
    path = root / name
    if not path.is_file() or path.is_symlink():
        raise ValueError("missing pinned PNG")
    try:
        data = corpus.git(root, "--no-lazy-fetch", "--no-replace-objects", "cat-file", "blob",
                          f"{corpus.REV}:{name}")
    except subprocess.CalledProcessError as exc:
        raise ValueError("missing pinned PNG") from exc
    asset = png.describe(data, samples=True)
    if name in external_assets.IMAGES:
        digest = hashlib.sha256(data).hexdigest()
        if digest != external_assets.IMAGES[name]:
            raise ValueError("untrusted external PNG")
        asset["asset_sha256"] = digest
    return asset


def load(fixture, source):
    base = "/" + corpus.GRID + "/" + fixture.path.relative_to(fixture.grid).as_posix()
    url = urlsplit(urljoin(base, source))
    if (url.netloc or url.scheme or url.fragment or url.query or not source or
            (url.path != "/" + corpus.SHARED_PNG and url.path[1:] not in external_assets.IMAGES and
             not re.fullmatch(r"/css/(?:css-grid|support)/[\w/-]+\.png", url.path))):
        raise ValueError("image outside verified PNG set")
    return _read(fixture.grid.parents[1], url.path[1:])


def replaced(fixture, tag, data, safe):
    # Valid integer presentation hints feed the inert CSS cascade. The
    # bitmap's natural size is separate (PNG header or canvas dimensions).
    for axis in ("width", "height"):
        if axis in data:
            if not re.fullmatch("[1-9][0-9]{0,3}", data[axis]) or int(data[axis]) > 4096:
                raise ValueError("unsupported image dimension hint")
            safe[axis] = data[axis]
    allowed = {"src", "alt"} if tag == "img" else set()
    if data.keys() - safe.keys() - allowed:
        raise ValueError("unsupported image attributes")
    if tag == "canvas":
        return dict(image_width=int(safe.get("width", 300)),
                    image_height=int(safe.get("height", 150)), image_canvas=True)
    return load(fixture, data.get("src", ""))


def replace(fixture, css):
    images = {}

    def marker(match):
        kind = "background" if match.re is BACKGROUND else "image"
        name = f'url("https://wpt.invalid/{kind}{len(images)}")'
        images[name] = load(fixture, match[2])
        return match[1] + name
    css = BACKGROUND.sub(marker, css)
    return CONTENT.sub(marker, css), images


def _background(data, n, style, image):
    # A repeated opaque uniform image fills the border box exactly like
    # a solid background. Do not approximate scaled, clipped, layered,
    # externally positioned or nonuniform bitmaps this way.
    css = data.get("css", "") + ";" + n.get("attrs", {}).get("style", "")
    if (n["tag"] != "div" or n.get("image") or n.get("offsets") or n["text"].strip() or
            image.keys() != {"image_width", "image_height", "image_r", "image_g", "image_b"} or
            re.search(r"\bbackground(?!-image\b)[-\w]*\s*:|\\", css, re.I) or
            style.keys() & {"background-clip", "background-color", "content"} or
            any(style.get(axis) != f"{image['image_'+axis]}px" for axis in ("width", "height"))):
        raise ValueError("unsupported background image")
    style.pop("background-image")
    style["background-color"] = "rgb(" + ", ".join(str(image["image_"+c]) for c in "rgb") + ")"


def attach(data, styles):
    nodes = data["nodes"]
    for n, style in zip(nodes, styles, strict=True):
        source = style.get("background-image", "")
        if source.startswith('url("https://wpt.invalid/background') and source in data.get("images", {}):
            _background(data, n, style, data["images"][source])
        if "content" not in style:
            continue
        source = style.pop("content")
        if (source not in data.get("images", {}) or n.get("image") or n["tag"] != "div" or
                n["text"].strip() or n.get("offsets")):
            raise ValueError("unsupported generated image content")
        n["image"] = data["images"][source]
    generated_images.attach_pair(data, styles)


def reference(node, style):
    data = node["image"]
    if (style.keys() - {"selected", "display", "overflow-x", "overflow-y"}
            or any(style.get("overflow-" + d, "clip") != "clip" for d in "xy")):
        raise ValueError("unsupported reference image")
    if "texels" in data:
        from .image_raster import scanlines
        return scanlines(data, 0, 0)
    if "image_r" not in data:
        raise ValueError("missing reference image color")
    return [[0, 0, data["image_width"], data["image_height"],
             data["image_r"], data["image_g"], data["image_b"]]]
