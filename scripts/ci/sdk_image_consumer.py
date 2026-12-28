"""Exercise a native Release installation outside the tree, without a GUI."""

import argparse
from importlib import import_module
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

from phase_g_image_codec import codec_layout
from sdk_consumer_links import audit_orders
from sdk_consumer_matrix import checked_cases
from sdk_image_contract import CASES, check_members, check_package
from sdk_image_symbols import check_symbols
from sdk_package_provenance import sha256

ROOT = Path(__file__).resolve().parents[2]


def stage_sample(source):
    source.mkdir()
    for name in ("CMakeLists.txt", "gif_only_decode_test.cpp"):
        shutil.copyfile(ROOT / "tests/ci/sdk_images" / name, source / name)
    for name in ("image_samples.hpp", "image_decode_test.cpp", "gif_decode_test.cpp"):
        shutil.copyfile(ROOT / "tests/assets" / name, source / name)


def consume(work, sdk, platform, layout, archives, links, *, phase_g=False, frameworks=(), check_binary=None,
            compiler=None):
    """Also usable on a local SDK subset: make no claim about release provenance."""
    win = platform == "windows"
    source, build = work / "images", work / "images-build"
    stage_sample(source)
    query = build / ".cmake/api/v1/query"
    query.mkdir(parents=True)
    (query / "codemodel-v2").touch()
    if compiler is None:
        compiler = shutil.which("cl.exe" if win else "g++")
    if platform == "macos":
        compiler = subprocess.check_output(["xcrun", "--find", "clang++"], text=True).strip()
    if not compiler:
        raise ValueError("Use a native developer shell with a C++23 compiler")
    symbols = check_symbols(sdk, archives, platform, compiler)
    configure = ["cmake", "-S", source, "-B", build, "-G", "Ninja" if win else "Unix Makefiles",
                 "-DCMAKE_BUILD_TYPE=Release", f"-DCMAKE_CXX_COMPILER={compiler}"]
    if phase_g:
        configure += [f"-DPHASE_G_INCLUDE={sdk}/include",
                      "-DPHASE_G_LIBRARIES=" + ";".join((sdk / lib).as_posix() for lib in links)]
    else:
        configure.append(f"-Dcgpui_DIR={sdk}/lib/cmake/cgpui")
    if platform == "macos":
        configure += ["-DCMAKE_OSX_ARCHITECTURES=arm64", "-DCMAKE_OSX_DEPLOYMENT_TARGET=26.0"]
    env = dict(os.environ, LC_ALL="C")
    for key in ("CMAKE_PREFIX_PATH", "CMAKE_TOOLCHAIN_FILE", "CPATH", "CPLUS_INCLUDE_PATH",
                "LIBRARY_PATH", "CXXFLAGS", "CPPFLAGS", "LDFLAGS", "CL", "_CL_", "LINK", "_LINK_"):
        env.pop(key, None)

    def run(cmd):
        subprocess.run(cmd, env=env, cwd=work, check=True, timeout=180)

    run(configure)
    expected = {f"sdk_{case}_consumer": [links] for case in CASES}
    actual = audit_orders(build, sdk, links, expected, frameworks=frameworks)
    run(["cmake", "--build", build, "--parallel", "1", "--verbose"])
    programs = {}
    for case in CASES:
        target = f"sdk_{case}_consumer"
        binary = build / (target + (".exe" if win else ""))
        if check_binary:
            check_binary(binary, "arm64")
        members = check_members(build / f"{target}.map", platform, layout, case)
        programs[target] = dict(bytes=binary.stat().st_size, sha256=sha256(binary), members=members)
    log = work / "images.xml"
    run(["ctest", "--test-dir", build, "--no-tests=error", "--output-on-failure", "--output-junit", log])
    return dict(layout=layout, links=actual, symbols=symbols, tests=checked_cases(log, actual), programs=programs)


def verify(work, sdk, *, phase_g=False, check_binary=None):
    platform = {"win32": "windows", "linux": "linux", "darwin": "macos"}[sys.platform]
    sdk = sdk.resolve(strict=True)
    manifest = json.loads((sdk / "manifest.json").read_text("utf-8-sig"))
    layout = codec_layout(ROOT, platform)
    archives, links = check_package(sdk, manifest, platform, layout, phase_g=phase_g)
    if not phase_g:
        graph = import_module("sdk-package").link_order(ROOT, platform)
        if manifest["link_names"] != [item["name"] for item in graph]:
            raise ValueError("Installed SDK order differs from the workbench dependency graph")
    report = consume(work, sdk, platform, layout, archives, links, phase_g=phase_g, check_binary=check_binary,
                     frameworks=manifest["frameworks"] if platform == "macos" else ())
    print(json.dumps(report, sort_keys=True))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("prefix", type=Path)
    parser.add_argument("--phase-g", action="store_true", help="raw Windows/Linux package, not an SDK")
    args = parser.parse_args()
    with TemporaryDirectory(prefix="CGPUI images ") as tmp:
        verify(Path(tmp).resolve(), args.prefix, phase_g=args.phase_g)
