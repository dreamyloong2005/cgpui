"""Time the Windows ZIP writer and Python extractor on verified local SDK matrix installs."""

import argparse
from importlib import import_module
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from time import perf_counter_ns
from zipfile import ZipFile, ZIP_STORED, ZIP_DEFLATED

from release_zip import deflate_versions
from sdk_package_provenance import sha256
from sdk_zip_trial import inventory

ARCHIVE = import_module("create-release-artifact")
METHODS = {"stored": ZIP_STORED, "deflate-9": ZIP_DEFLATED}


def check_files(root: Path, receipt: dict) -> None:
    files = []
    for name, path in ARCHIVE.archive_files(root):
        if path.is_symlink() or path.resolve() != path:
            raise ValueError(f"Unexpected SDK link: {name}")
        files.append(dict(path=name, size=path.stat().st_size, sha256=sha256(path)))
    if not files or files != receipt["files"] or sum(f["size"] for f in files) != receipt["extracted_bytes"]:
        raise ValueError("SDK stage or extracted files differ from the matrix")


def original(folder: Path, receipt: dict) -> list:
    path = folder / "local.zip"
    if (path.resolve() != path or path.stat().st_size != receipt["archive_bytes"]
            or sha256(path) != receipt["archive_sha256"]):
        raise ValueError("Expected the original local SDK ZIP")
    # Measure the same installed tree that the matrix's CMake clients
    # consumed, never a staging directory or the current checkout.
    check_files(folder / "Local SDK", receipt)
    with ZipFile(path) as package:
        return inventory(package, receipt, ZIP_STORED)


def paired(stage: Path, destination: Path, receipt: dict, metadata: list, pairs: int) -> dict:
    destination.mkdir()
    results, samples = {}, []
    for index in range(pairs):
        for method in (METHODS if index % 2 == 0 else reversed(METHODS)):
            with TemporaryDirectory(dir=destination) as temp:
                target = Path(temp) / (method + ".zip")
                start = perf_counter_ns()
                ARCHIVE.write_zip(target, stage, "Local SDK", ARCHIVE.DEFAULT_SOURCE_DATE_EPOCH, method=method)
                write_ns = perf_counter_ns() - start
                info = dict(archive_bytes=target.stat().st_size, archive_sha256=sha256(target))
                if method == "stored" and info["archive_sha256"] != receipt["archive_sha256"]:
                    raise ValueError("Default writer changed the original stored bytes")
                if results.setdefault(method, info) != info:
                    raise ValueError("Repeated ZIP writer output differs")
                with ZipFile(target) as package:
                    if inventory(package, receipt, METHODS[method]) != metadata:
                        raise ValueError("ZIP metadata changed")
                # Time only extraction to a new directory. This is a warm
                # read after verification, not a simulation of a cold install.
                start = perf_counter_ns()
                with ZipFile(target) as package:
                    package.extractall(temp)
                extract_ns = perf_counter_ns() - start
                check_files(Path(temp) / "Local SDK", receipt)
                samples.append(dict(pair=index, method=method, write_ns=write_ns, extract_ns=extract_ns))
                if not index:
                    target.rename(destination / target.name)
    check_files(stage, receipt)
    return dict(files=len(receipt["files"]), extracted_bytes=receipt["extracted_bytes"],
                archives=results, samples=samples)


def measure(matrix: Path, output: Path, pairs: int) -> dict:
    matrix, output = matrix.resolve(strict=True), output.resolve()
    if output.is_relative_to(matrix) or not 2 <= pairs <= 16 or pairs % 2:
        raise ValueError("Use a separate output directory and 2 to 16 even pairs")
    source = matrix / "offscreen.json"
    digest = sha256(source)
    report = json.loads(source.read_bytes())
    variants = report["variants"]
    if (report["schema_version"] != 1 or report["origin"]["platform"] != "windows"
            or set(variants) != {"base", "offscreen"}):
        raise ValueError("Expected a local Windows offscreen comparison")
    if output.exists():
        raise FileExistsError(output)
    metadata = {name: original(matrix / name, receipt) for name, receipt in variants.items()}
    output.mkdir()
    result = dict(schema_version=1, scope="local SDK ZIP; warm Python extraction, not a release",
                  matrix_sha256=digest, compressor=deflate_versions(), pairs=pairs, variants={})
    for name, receipt in variants.items():
        result["variants"][name] = paired(matrix / name / "Local SDK", output / name, receipt, metadata[name], pairs)
    if sha256(source) != digest:
        raise ValueError("Matrix changed during ZIP comparison")
    with (output / "benchmark.json").open("x", encoding="utf-8") as stream:
        json.dump(result, stream, indent=2)
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("matrix", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, default=4)
    args = parser.parse_args()
    print(json.dumps(measure(args.matrix, args.output, args.pairs)))
