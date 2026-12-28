"""Validation of the mcpp, LLVM, APK and logcat outputs of the Android probe."""
from pathlib import Path
import re
from zipfile import ZIP_STORED, ZipFile

ABIS = {"aarch64-linux-android": "arm64-v8a", "x86_64-linux-android": "x86_64"}
LIBRARY = "libcgpui_mobile_probe.so"


def library_path(data, triple):
    target = data["configuration"]["target"]
    if (data["status"] != "ok" or target["identity"] != triple or target["fallback"]
            or target["provider"] != "android-ndk"):
        raise ValueError(f"Not an NDK build of {triple}: {target}")
    matches = [Path(item["path"]) for item in data["artifacts"]
               if item["kind"] == "shared" and item["name"] == "cgpui_mobile_probe"]
    if len(matches) != 1 or matches[0].name != LIBRARY:
        raise ValueError(f"Expected one {triple} probe library, got {matches}")
    return matches[0]


def check_elf(report, abi):
    machine = {"arm64-v8a": "AArch64", "x86_64": "Advanced Micro Devices X86-64"}[abi]
    if not re.search(rf"Machine:\s+{machine}\s*$", report, re.M):
        raise ValueError(f"Wrong ELF machine for {abi}")
    loads = [line.split() for line in report.splitlines() if line.lstrip().startswith("LOAD ")]
    if not loads or any(int(fields[-1], 0) < 16384 for fields in loads):
        raise ValueError(f"Missing or misaligned PT_LOAD for {abi}")
    needed = set(re.findall(r"\(NEEDED\).*?\[([^\]]+)\]", report))
    if "libc.so" not in needed or needed - {"libc.so", "libdl.so", "libm.so"}:
        raise ValueError(f"Unexpected runtime dependencies: {needed}")
    if not re.search(r"FUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"
                     r"Java_org_cgpui_probe_ProbeActivity_runProbe$", report, re.M):
        raise ValueError(f"No exported JNI probe for {abi}")


def check_apk(apk, libraries):
    entries = {f"lib/{abi}/{LIBRARY}": libraries[abi] for abi in ABIS.values()}
    with ZipFile(apk) as package:
        if sorted(n for n in package.namelist() if n.startswith("lib/")) != sorted(entries):
            raise ValueError("APK native library inventory differs from the probe")
        for name, content in entries.items():
            if package.getinfo(name).compress_type != ZIP_STORED or package.read(name) != content:
                raise ValueError(f"Compressed or mismatched APK entry: {name}")


def launch_result(log, run):
    current = [line for line in log.splitlines() if line.startswith(f"run={run} ")]
    pattern = rf"run={run} status=0 api=\d+ arch=\S+ page=\d+"
    if len(current) != 1 or not re.fullmatch(pattern, current[0]):
        raise ValueError(f"No unique successful core result for run {run}: {current}")
    return current[0]
