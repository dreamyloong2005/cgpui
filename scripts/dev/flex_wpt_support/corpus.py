"""Fetch Flexbox into its own sparse cache. Existing checkouts are read-only."""
from hashlib import sha1, sha256
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[3]
REV = "ecc74141f71eda7b46d1ec2eb35d53f628ceb670"
TREE = "66f855507df81c3e44688fd81eda655c56e78a98"
FLEX = "css/css-flexbox"
CACHE = ROOT / "build/flex-wpt" / REV
REMOTE = "https://github.com/web-platform-tests/wpt.git"
SOURCES = "ea881385196bf64e780aa5e426a3e654381b859dcdc6175aa977be6795675257"
ASSETS = "b8969ba98fbd12d106ddf1fc7a1c6b6740116be90e9c09b55ef4546b19821354"
SHARED = (
    "common/blank.html", "common/reftest-wait.js", "common/rendering-utils.js",
    "css/reference/blank.html", "css/reference/pass_if_two_words.html",
    "css/reference/ref-filled-green-100px-square-only.html",
    "css/reference/ref-filled-green-100px-square.xht",
    "css/reference/ref-filled-green-200px-square.html", "css/support",
    "fonts/Ahem.ttf", "fonts/ahem.css", "resources/check-layout-th.js",
    "resources/testharness.js", "resources/testharnessreport.js",
)


def git(root, *args, data=None):
    return subprocess.run(["git", "-C", root, "--no-lazy-fetch", "--no-replace-objects", *args],
                          check=True, input=data, stdout=subprocess.PIPE).stdout


def files(root, *paths):
    rows = git(root, "ls-tree", "-r", "-z", REV, "--", *paths)
    result = {}
    for row in rows.split(b"\0"):
        if not row:
            continue
        info, raw = row.split(b"\t", 1)
        mode, kind, digest = info.split()
        name = raw.decode()
        if (kind != b"blob" or mode not in (b"100644", b"100755") or
                Path(name).anchor or ".." in Path(name).parts or "\\" in name):
            raise ValueError(f"unexpected WPT entry: {name}")
        result[name] = digest
    return result


def checked_bytes(root, entries, expected):
    """Hash both the file names and contents, including shared scripts and fonts."""
    digest = sha256()
    result = {}
    for name, blob in sorted(entries.items()):
        path = root / name
        if path.is_symlink() or path.resolve() != path:
            raise ValueError(f"redirected WPT path: {name}")
        raw = path.read_bytes()
        if sha1(b"blob %d\0" % len(raw) + raw).hexdigest().encode() != blob:
            raise ValueError(f"WPT content mismatch: {name} (use unmodified LF sources)")
        digest.update(name.encode() + b"\0" + sha256(raw).digest())
        result[name] = raw
    if digest.hexdigest() != expected:
        raise ValueError("incomplete or modified WPT input set")
    return result


def verify(root):
    if not (root / ".git").exists():
        raise ValueError(f"not a WPT checkout: {root}")
    if git(root, "rev-parse", f"{REV}:{FLEX}").strip().decode() != TREE:
        raise ValueError(f"unexpected Flexbox tree in {root}")
    entries = files(root, FLEX)
    checked_bytes(root, entries, SOURCES)
    checked_bytes(root, files(root, *SHARED), ASSETS)
    return sorted(name.removeprefix(FLEX + "/") for name in entries)


def fetch(root):
    from .manifest_generator import tool_files

    root.mkdir()
    git(root, "init", "-q")
    git(root, "remote", "add", "origin", REMOTE)
    git(root, "config", "remote.origin.promisor", "true")
    git(root, "config", "remote.origin.partialclonefilter", "blob:none")
    git(root, "-c", "protocol.version=2", "fetch", "--depth=1", "--no-tags",
        "--filter=blob:none", "origin", REV)
    git(root, "update-ref", "refs/heads/pinned", REV)
    entries = files(root, FLEX, *SHARED) | tool_files(root)
    git(root, "-c", "fetch.negotiationAlgorithm=noop", "fetch", "--no-write-fetch-head",
        "--no-auto-gc", "--recurse-submodules=no", "--filter=blob:none", "--no-tags",
        "--stdin", "origin", data=b"\n".join(sorted(set(entries.values()))) + b"\n")
    git(root, "-c", "core.autocrlf=false", "checkout", REV,
        "--pathspec-from-file=-", "--pathspec-file-nul",
        data=b"\0".join(name.encode() for name in entries))


def checkout(root=None):
    path = Path(root).resolve() if root is not None else CACHE / "upstream"
    if root is None and not path.exists():
        CACHE.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
            staged = Path(tmp) / "upstream"
            fetch(staged)
            names = verify(staged)
            staged.rename(path)
            return path / FLEX, names
    return path / FLEX, verify(path)
