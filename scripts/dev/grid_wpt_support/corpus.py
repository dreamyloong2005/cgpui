"""Fetch and verify a fixed upstream WPT subtree, including its helper sources."""
import hashlib
from pathlib import Path
import subprocess

from . import external_assets

ROOT = Path(__file__).resolve().parents[3]
REV = "ecc74141f71eda7b46d1ec2eb35d53f628ceb670"
TREE = "a4a95e7f73bffcb8666ad9a364a1a5f364214119"
CACHE = ROOT / "build/grid-wpt" / REV
REMOTE = "https://github.com/web-platform-tests/wpt.git"
GRID = "css/css-grid"
SHARED_PNG = "images/green-100x50.png"
SHARED_PNG_SHA256 = "c72b864387aae082f76e76c85be95a3542815475cd3419070a47048f16aaaed9"
REFERENCES = ("css/reference/ref-filled-green-100px-square-only.html",
              "css/reference/ref-filled-green-100px-square.xht",
              "css/reference/ref-filled-green-200px-square.html",
              "css/reference/ref-filled-green-300px-square.html", *external_assets.REFERENCES)
PATHS = (GRID, "css/support", "resources/check-layout-th.js", "resources/testharness.js",
         "fonts/ahem.css", SHARED_PNG, *REFERENCES, *external_assets.IMAGES, *external_assets.SCRIPTS)


def git(folder, *args, data=None):
    return subprocess.run(["git", "-C", folder, *args], check=True, input=data,
                          stdout=subprocess.PIPE).stdout


def fetch(folder):
    # Write only to a new cache. In particular, never checkout over an
    # existing WPT tree or modify a path supplied with --wpt-root.
    folder.mkdir(parents=True, exist_ok=False)
    git(folder, "init", "-q")
    git(folder, "remote", "add", "origin", REMOTE)
    git(folder, "config", "remote.origin.promisor", "true")
    git(folder, "config", "remote.origin.partialclonefilter", "blob:none")
    git(folder, "-c", "protocol.version=2", "fetch", "--depth=1", "--no-tags",
        "--filter=blob:none", "origin", REV)
    git(folder, "update-ref", "refs/heads/pinned", REV)
    objects = git(folder, "--no-lazy-fetch", "rev-list", "--objects",
                  "--missing=print", REV, "--", *PATHS)
    missing = [row[1:] for row in objects.splitlines() if row.startswith(b"?")]
    if missing:
        git(folder, "-c", "fetch.negotiationAlgorithm=noop", "fetch",
            "--no-write-fetch-head", "--no-auto-gc", "--recurse-submodules=no",
            "--filter=blob:none", "--no-tags", "--stdin", "origin",
            data=b"\n".join(missing) + b"\n")
    git(folder, "-c", "core.autocrlf=false", "checkout", REV, "--", *PATHS)


def verify(folder):
    if not (folder / ".git").exists():
        raise ValueError(f"not a WPT checkout: {folder}")
    def pinned(*args):
        return git(folder, "--no-lazy-fetch", "--no-replace-objects", *args)
    if pinned("rev-parse", f"{REV}:{GRID}").strip().decode() != TREE:
        raise ValueError(f"unexpected WPT Grid tree in {folder}")
    files = []
    extra = external_assets.ALL.copy()
    for row in pinned("ls-tree", "-r", "-z", REV, "--", *PATHS).split(b"\0"):
        if not row:
            continue
        info, name = row.split(b"\t", 1)
        mode, kind, digest = info.split()
        path = folder / name.decode()
        if kind != b"blob" or mode not in (b"100644", b"100755") or path.is_symlink():
            raise ValueError(f"unexpected WPT entry: {path}")
        raw = path.read_bytes()
        if hashlib.sha1(b"blob %d\0" % len(raw) + raw).hexdigest().encode() != digest:
            raise ValueError(f"WPT content mismatch: {path} (use unmodified LF sources)")
        if digest256 := extra.pop(name.decode(), None):
            if hashlib.sha256(raw).hexdigest() != digest256:
                raise ValueError(f"untrusted Grid WPT external asset: {path}")
        if name.startswith(b"css/css-grid/"):
            files.append(path.relative_to(folder / GRID).as_posix())
    if extra:
        raise ValueError(f"missing pinned external WPT files: {sorted(extra)}")
    if len(files) != 3991:
        raise ValueError("incomplete pinned WPT tree")
    return files


def _cache_asset(folder, relative, sha256):
    # Only materialize individual missing inputs from their pinned objects.
    # Never replace a cache file, or change a caller's --wpt-root.
    if Path(relative).anchor or ".." in Path(relative).parts:
        raise ValueError("unexpected Grid WPT cache path")
    path = folder / relative
    if path.exists():
        return
    if (not (folder / ".git").is_dir() or path.is_symlink() or path.parent.is_symlink() or
            path.parent.resolve() != folder.resolve() / Path(relative).parent):
        raise ValueError("unexpected Grid WPT cache layout")
    data = git(folder, "--no-replace-objects", "cat-file", "blob", f"{REV}:{relative}")
    if hashlib.sha256(data).hexdigest() != sha256:
        raise ValueError("untrusted Grid WPT cache asset")
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("xb") as stream:
        stream.write(data)


def _upgrade(folder):
    from .wpt_replay import SCRIPTS
    _cache_asset(folder, "resources/testharness.js", SCRIPTS["testharness.js"])
    _cache_asset(folder, SHARED_PNG, SHARED_PNG_SHA256)


def checkout(path=None):
    folder = path.resolve() if path else CACHE / "upstream"
    if not path and not folder.exists():
        fetch(folder)
    elif not path:
        _upgrade(folder)
        for relative, digest in external_assets.ALL.items():
            _cache_asset(folder, relative, digest)
    return folder / GRID, verify(folder)
