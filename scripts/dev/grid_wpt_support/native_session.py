"""One mcpp-built adapter image for a strict run and its follow-up controls."""
from contextlib import contextmanager
from contextvars import ContextVar
from hashlib import file_digest
import os
from pathlib import Path
import subprocess
import tempfile

from .corpus import CACHE, ROOT

_active = ContextVar("grid_wpt_native", default=None)


def _build(data, capture):
    command = (["pwsh", "-NoProfile", "-File", "scripts/dev/test.ps1"]
               if os.name == "nt" else ["bash", "scripts/dev/test.sh"])
    env = dict(os.environ, CGPUI_GRID_WPT=str(data))
    env.pop("CGPUI_GRID_WPT_CAPTURE", None)
    if capture:
        env["CGPUI_GRID_WPT_CAPTURE"] = "1"
    subprocess.run(command + ["-p", "tests/ui", "grid_wpt_test"], cwd=ROOT, check=True, env=env)


def _hash(image):
    if image.is_symlink() or not image.is_file() or not image.stat().st_size:
        raise ValueError("missing native Grid adapter image")
    with image.open("rb") as stream:
        return file_digest(stream, "sha256").hexdigest()


class _Session:
    def __init__(self, folder):
        self.image = folder / "grid_wpt_test.exe"
        self.digest = None

    def run(self, data):
        if self.digest is None:
            # The test host copies itself alongside its input while mcpp
            # still holds the build lock. Never look for an old target.
            _build(data, True)
            captured = data.parent / self.image.name
            self.digest = _hash(captured)
            captured.replace(self.image)
            return
        if _hash(self.image) != self.digest:
            raise ValueError("native Grid adapter image changed between checks")
        env = dict(os.environ, CGPUI_GRID_WPT=str(data))
        env.pop("CGPUI_GRID_WPT_CAPTURE", None)
        subprocess.run([str(self.image)], check=True, cwd=ROOT, env=env)


def run(data):
    current = _active.get()
    if current is None:
        _build(data, False)
    else:
        current.run(data)


@contextmanager
def adapter(enabled):
    if not enabled:
        yield None
        return
    CACHE.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        session = _Session(Path(tmp))
        token = _active.set(session)
        try:
            yield session
        finally:
            _active.reset(token)
