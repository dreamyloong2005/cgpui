"""Bind installed SDK archives to one successful native mcpp invocation."""

from hashlib import sha256
import json
from pathlib import Path

HELLO = "hello-window/hello_window"
WORKBENCH = "example-workbench/example_workbench"


def current_result(pointer, platform, profile):
    """Read only the workspace's current result, never a directory or mtime guess."""
    latest = json.loads(pointer.read_bytes())["data"]
    result = Path(latest["result"]).resolve(strict=True)
    if latest["status"] != "ok" or not result.is_relative_to(pointer.parent):
        raise ValueError("Expected successful mcpp build in this workspace")
    payload = result.read_bytes()
    record = json.loads(payload)
    data = record["data"]
    config = data["configuration"]
    build = Path(config["outputDir"]).resolve(strict=True)
    if (data["status"] != "ok" or not latest["finishedAt"] or latest["finishedAt"] != data["finishedAt"]
            or config["profile"] != profile or build != result.parent
            or not config["triple"].startswith("x86_64-") or f"-{platform}-" not in config["triple"]):
        raise ValueError(f"Expected a native {profile.capitalize()} x86_64 build")
    return record, build, sha256(payload).hexdigest()


def require_artifacts(data, build, platform, libraries, library_file, *, with_demo=False):
    """An old archive on disk does not prove this build produced the selected library."""
    def check(kind, name, expected):
        matches = [(row["kind"], row["name"], Path(row["path"])) for row in data["artifacts"]
                   if row["name"] == name or Path(row["path"]) == expected]
        if (matches != [(kind, name, expected)] or not expected.is_file()
                or expected.resolve() != expected or not expected.stat().st_size):
            raise ValueError(f"Missing or ambiguous {kind} artifact in this invocation: {name}")

    for lib in libraries:
        check("static", lib["name"], library_file(build, lib, platform))
    suffix = ".exe" if platform == "windows" else ""
    for entry in (HELLO, WORKBENCH) if with_demo else (WORKBENCH,):
        check("bin", Path(entry).name, build / "bin" / (entry + suffix))
