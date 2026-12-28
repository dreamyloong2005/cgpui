"""Select the Phase G renderer archive layout from mcpp, not build leftovers."""

from argparse import ArgumentParser
from importlib import import_module
from pathlib import Path
import tomllib

cfg_matches = import_module("sdk-package").cfg_matches


def codec_layout(repo: Path, platform: str) -> str:
    packages = repo / "packages"
    renderer = packages / "renderer"
    manifest = tomllib.loads((renderer / "mcpp.toml").read_text("utf-8"))
    tables = [manifest]
    tables.extend(table for selector, table in manifest.get("target", {}).items()
                  if cfg_matches(selector, platform))

    codec = packages / "image-codec"
    enabled = False
    for table in tables:
        deps = table.get("dependencies", {}).get("cgpui", {})
        if "image-codec" not in deps:
            continue
        entry = deps["image-codec"]
        path = entry.get("path") if isinstance(entry, dict) else None
        if not isinstance(path, str) or (renderer / path).resolve() != codec.resolve():
            raise SystemExit("unexpected cgpui.image-codec dependency in renderer")
        enabled = True
    if not enabled:
        return "embedded"

    spec = tomllib.loads((codec / "mcpp.toml").read_text("utf-8"))
    package = spec.get("package", {})
    libs = [name for name, target in spec.get("targets", {}).items()
            if target.get("kind") == "lib"]
    if (package.get("namespace") != "cgpui" or package.get("name") != "image-codec"
            or libs != ["cgpui_image_codec"]):
        raise SystemExit("unexpected cgpui.image-codec package or library target")
    return "split"


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("repo", type=Path)
    parser.add_argument("platform", choices=("windows", "linux"))
    args = parser.parse_args()
    print(codec_layout(args.repo, args.platform))
