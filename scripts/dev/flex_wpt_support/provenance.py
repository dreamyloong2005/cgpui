"""Stamp native reports with the input sources and the selected tooling."""
from hashlib import sha256
from pathlib import Path
import os
import subprocess

from .corpus import ROOT


def _output(argv):
    try:
        return subprocess.check_output(argv, cwd=ROOT, stderr=subprocess.DEVNULL,
                                       timeout=30).decode("utf-8").rstrip("\r\n")
    except (subprocess.SubprocessError, UnicodeError, OSError):
        return None


def workspace():
    paths = ["include", "src", "packages", "scripts/dev", "tests/ui", "tools/mcpp", "mcpp.toml"]
    raw = _output(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--", *paths])
    if not raw:
        return {"head": None, "inputs_sha256": None}
    stamp = sha256()
    entries = sorted(set(raw.rstrip("\0").split("\0")))
    for name in entries:
        file = ROOT / name
        if file.is_symlink():
            payload = b"link:" + os.fsencode(os.readlink(file))
        elif file.is_file():
            payload = b"file:" + file.read_bytes()
        else:
            payload = b"missing"
        stamp.update(name.encode() + b"\0" + sha256(payload).digest())
    return dict(head=_output(["git", "rev-parse", "HEAD"]), inputs_sha256=stamp.hexdigest(),
                inputs_count=len(entries), input_roots=paths)


def environment(browser):
    tool = os.environ.get("MCPP") or "mcpp"
    mcpp = _output([tool, "--version"])
    version = None
    if browser and Path(browser).is_file():
        if os.name == "nt":
            # Read version resources without opening another browser window.
            version = _output(["pwsh", "-NoProfile", "-Command",
                               "(Get-Item -LiteralPath '" + str(Path(browser).resolve()).replace("'", "''") +
                               "').VersionInfo.ProductVersion"])
        else:
            version = _output([str(Path(browser).resolve()), "--version"])
    return dict(mcpp=mcpp, cascade_browser=Path(browser).name if browser else None, browser_version=version)
