"""Make local, non-release SDK subsets from a single successful mcpp build."""

from importlib import import_module
from pathlib import Path
import shutil
import tarfile
import tomllib
from types import SimpleNamespace
import zipfile

from sdk_package_artifacts import HELLO, WORKBENCH, current_result, require_artifacts
from sdk_package_headers import validate_sdk_headers
from sdk_package_components import consumer_files
from sdk_package_provenance import compiler_info, sha256

PACKER = import_module("sdk-package")
ARCHIVE = import_module("create-release-artifact")
ROOT = Path(__file__).resolve().parents[2]


def inputs(workspace, platform, *, with_offscreen=False, full=False):
    """Validate the eight variants, offscreen alone, or all groups and both demos."""
    legacy = full or not with_offscreen
    with_offscreen = full or with_offscreen
    workspace = workspace.resolve(strict=True)
    runtime = "toolchain-coupled" if platform == "windows" else "host-coupled"
    manifest = tomllib.loads((workspace / "mcpp.toml").read_text("utf-8"))
    if manifest["workspace"]["build"]["cxx_runtime"] != runtime:
        raise ValueError(f"Expected an SDK packaging workspace with {runtime}")
    members = {(workspace / name).resolve() for name in manifest["workspace"]["members"]}
    if ROOT / "packages/ui" not in members or any(not path.is_relative_to(ROOT) for path in members):
        raise ValueError("Use a workspace generated from this checkout")
    record, build, digest = current_result(workspace / "target/.last-result.json", platform, "release")
    data = record["data"]
    config = data["configuration"]
    args = SimpleNamespace(repo_root=ROOT, platform=platform, build_dir=build, workspace=workspace,
                           profile="release", result_sha256=digest, with_offscreen=with_offscreen,
                           with_tools=legacy, with_widgets=legacy, with_content=legacy,
                           executable=[HELLO, WORKBENCH] if full else [],
                           runtime="MD" if platform == "windows" else None)
    base = PACKER.link_order(ROOT, platform)
    all_libs = base + PACKER.optional_libraries(args, base)
    if with_offscreen:
        require_artifacts(data, build, platform, all_libs, PACKER.library_file, with_demo=full)
    else:
        files = {Path(item["path"]).resolve() for item in data["artifacts"] if item["kind"] == "static"}
        for lib in all_libs:
            if PACKER.library_file(build, lib, platform) not in files:
                raise ValueError(f"Library not built by this invocation: {lib['name']}")
        if not any(item["name"] == "example_workbench" and item["kind"] == "bin" for item in data["artifacts"]):
            raise ValueError("Build example_workbench for the system link order")
    flags = PACKER.link_edge(build, "example_workbench")
    system, _ = PACKER.system_libraries(flags, platform, {lib["name"] for lib in base})
    if not system:
        raise ValueError("Missing native system link inputs")
    origin = dict(platform=platform, runtime=runtime, compiler=compiler_info(build, platform),
                  mcpp=record["mcpp"], configuration=config, command=data["command"],
                  system_libraries=system, result_sha256=digest)
    return args, base, origin


def relocate(source, folder, windows):
    """Round trip the real headers, libraries, config and samples. No release receipt."""
    name = "Local SDK"
    epoch = ARCHIVE.DEFAULT_SOURCE_DATE_EPOCH
    if windows:
        path = folder / "local.zip"
        ARCHIVE.write_zip(path, source, name, epoch)
        with zipfile.ZipFile(path) as package:
            package.extractall(folder)
    else:
        path = folder / "local.tar.gz"
        ARCHIVE.write_tar_gz(path, source, name, epoch)
        with tarfile.open(path, "r:gz") as package:
            package.extractall(folder, filter="data")
    sdk = folder / name
    entries = PACKER.file_entries(source)
    if entries != PACKER.file_entries(sdk):
        raise ValueError("Local SDK contents changed during archive round trip")
    validate_sdk_headers(sdk)
    return sdk, dict(archive_bytes=path.stat().st_size, archive_sha256=sha256(path),
                     extracted_bytes=sum(item["size"] for item in entries), files=entries)


def stage(folder, args, base, system):
    folder.mkdir()
    source = folder / "stage"
    shutil.copytree(ROOT / "include/cgpui", source / "include/cgpui", symlinks=True)
    validate_sdk_headers(source)
    components = PACKER.optional_libraries(args, base)
    PACKER.copy_libraries(args, base + components, source)
    PACKER.copy_programs(args, source)
    PACKER.copy_sdk_licenses(ROOT, source, args.platform)
    PACKER.write_cmake(source, PACKER.project_version(ROOT), args.platform, "release",
                       args.runtime, base, system, components)
    sdk, receipt = relocate(source, folder, args.platform == "windows")
    receipt["components"] = PACKER.component_manifest(components)
    return sdk, receipt


def common_sample(sdk, destination, args):
    """Copy only reviewed sources from the combined installation for a path control."""
    if not (args.with_tools and args.with_widgets and args.with_content):
        raise ValueError("The source control needs the combined sample")
    destination.mkdir()
    for name in consumer_files(args):
        (destination / name).parent.mkdir(exist_ok=True)
        shutil.copyfile(sdk / "share/cgpui/sdk_consumer" / name, destination / name)
