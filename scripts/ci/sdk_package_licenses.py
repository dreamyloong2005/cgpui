"""Stage the reviewed SDK notices before the package inventories are written."""

from pathlib import Path
import shutil


def copy_sdk_licenses(repo: Path, root: Path, platform: str) -> list[str]:
    repo, root = repo.resolve(), root.resolve()
    # The renderer embeds derived Unicode data even in the default SDK.
    notices = {"Unicode-3.0.txt": "docs/licenses/Unicode-3.0.txt"}
    if platform == "macos":
        for path in ("lunasvg/LICENSE", "plutovg/LICENSE", "plutovg/source/FTL.TXT"):
            notices[path] = f"third_party/{path}"
    staged = []
    for name, path in notices.items():
        source = repo / path
        relative = f"metadata/licenses/{name}"
        target = root / relative
        if not source.is_file() or source.resolve() != source or not source.stat().st_size:
            raise SystemExit(f"missing or invalid SDK license: {source}")
        if target.resolve() != target:
            raise SystemExit(f"SDK license path must not traverse a symlink: {target}")
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
        staged.append(relative)
    return staged
