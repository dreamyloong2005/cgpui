"""Write deterministic ZIP members without buffering an entire static library."""

from pathlib import Path
import shutil
import sys
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
import zlib


def check_zip_output(output: Path, root: Path) -> None:
    # A streaming writer must never see its own growing file as an input.
    if output.resolve().is_relative_to(root.resolve()) or output.is_symlink():
        raise ValueError("ZIP output must be outside the input tree and not a symlink")
    if output.exists() and output.stat().st_nlink > 1:
        raise ValueError("ZIP output must not be hard-linked")


def write_member(archive: ZipFile, info: ZipInfo, path: Path) -> None:
    # ZipFile.open() does not inherit compression settings for caller-supplied
    # ZipInfo objects. Supplying the size up front also lets it select ZIP64.
    expected = path.stat().st_size
    info.file_size = expected
    info.compress_type = archive.compression
    if info.compress_type == ZIP_DEFLATED:
        if hasattr(info, "compress_level"):  # Public since Python 3.13.
            info.compress_level = 9
        else:
            info._compresslevel = 9
    with path.open("rb") as source, archive.open(info, "w") as target:
        shutil.copyfileobj(source, target, length=1024 * 1024)
    if info.file_size != expected or path.stat().st_size != expected:
        raise ValueError(f"ZIP input size changed while archiving: {path}")


def deflate_versions() -> dict:
    # Diagnostic only: tool versions are not part of the installed inventory.
    return dict(zip_method="deflate-9", python=sys.version.split()[0],
                zlib_build=zlib.ZLIB_VERSION, zlib_runtime=zlib.ZLIB_RUNTIME_VERSION)
