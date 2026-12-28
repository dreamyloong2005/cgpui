"""Compare download bytes only, using trusted local Windows offscreen SDK results."""
import argparse
from copy import copy
from hashlib import file_digest
import json
from pathlib import Path
import shutil
import sys
from tempfile import TemporaryFile
from zipfile import BadZipFile, ZipFile, ZIP_DEFLATED, ZIP_STORED
import zlib

from sdk_package_provenance import sha256 as file_hash


def inventory(package, receipt, method):
    """Accept only the flat, ordered inventory written by the local SDK archiver."""
    entries = package.infolist()
    names = [entry.filename for entry in entries]
    if (package.comment or not entries or names != sorted(set(names)) or
            len({name.casefold() for name in names}) != len(names)):
        raise ValueError("Unexpected SDK ZIP entries")
    files, metadata = [], []
    for entry in entries:
        root, _, path = entry.filename.partition("/")
        mode = entry.external_attr >> 16
        if (root != "Local SDK" or any(part in ("", ".", "..") or part.endswith((" ", "."))
                                       for part in path.split("/")) or ":" in path or "\\" in path or
                entry.orig_filename != entry.filename or entry.create_system != 3 or
                mode not in (0o644, 0o755, 0o100644, 0o100755) or entry.extra or entry.comment or
                entry.compress_type != method or entry.flag_bits & ~0x800):
            raise ValueError(f"Unexpected SDK ZIP member: {entry.filename}")
        metadata.append((entry.filename, entry.date_time, entry.external_attr, entry.CRC))
        with package.open(entry) as stream:
            digest = file_digest(stream, "sha256").hexdigest()
        files.append(dict(path=path, size=entry.file_size, sha256=digest))
    if (files != receipt["files"] or sum(item["size"] for item in files) != receipt["extracted_bytes"]):
        raise ValueError("SDK ZIP contents do not match the installed file inventory")
    return metadata


def compress(source: Path, destination: Path, receipt: dict) -> dict:
    if destination.exists():
        raise FileExistsError(destination)
    if (source.is_symlink() or source.stat().st_size != receipt["archive_bytes"]
            or file_hash(source) != receipt["archive_sha256"]):
        raise ValueError("Expected the original local SDK archive")
    # Never extract paths or rewrite the original package. Publish only after a
    # second pass has decoded every compressed entry and verified its SHA-256.
    with TemporaryFile() as tmp:
        try:
            with ZipFile(source) as original:
                before = inventory(original, receipt, ZIP_STORED)
                with ZipFile(tmp, "w") as trial:
                    for entry in original.infolist():
                        trial.writestr(copy(entry), original.read(entry), compress_type=ZIP_DEFLATED,
                                       compresslevel=9)
            with ZipFile(tmp) as check:
                if inventory(check, receipt, ZIP_DEFLATED) != before:
                    raise ValueError("ZIP metadata changed")
        except BadZipFile as error:
            raise ValueError("Damaged SDK ZIP") from error
        tmp.seek(0)
        with destination.open("xb") as output:
            shutil.copyfileobj(tmp, output)
    size = destination.stat().st_size
    return dict(archive_bytes=size, saved_bytes=receipt["archive_bytes"] - size,
                archive_sha256=file_hash(destination))


def measure(matrix, output):
    report = json.loads((matrix / "offscreen.json").read_bytes())
    if (report["schema_version"] != 1 or report["origin"]["platform"] != "windows" or
            set(report["variants"]) != {"base", "offscreen"}):
        raise ValueError("Expected a local Windows offscreen comparison")
    output.mkdir()
    variants = {key: compress(matrix / key / "local.zip", output / (key + ".zip"), receipt)
                for key, receipt in report["variants"].items()}
    result = dict(scope="local download trial; not a release", method="deflate-9",
                  python=sys.version.split()[0], zlib=zlib.ZLIB_RUNTIME_VERSION, variants=variants,
                  optional_bytes=variants["offscreen"]["archive_bytes"] - variants["base"]["archive_bytes"])
    with (output / "trial.json").open("x", encoding="utf-8") as stream:
        json.dump(result, stream, indent=2)
    print(json.dumps(result))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("matrix", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    measure(args.matrix, args.output)
