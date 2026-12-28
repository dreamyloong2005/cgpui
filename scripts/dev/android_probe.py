"""Build the M01 debug APK; only install on explicitly requested adb serials."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import secrets
import shutil
import subprocess
import time

from android_probe_checks import ABIS, LIBRARY, check_apk, check_elf, launch_result, library_path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "build/mobile/android"
APP = ROOT / "examples/mobile_demo/android"
APK = OUT / "gradle/outputs/apk/debug/cgpui-probe-debug.apk"
WINDOWS = os.name == "nt"


def run(log, *args, **kwargs):
    command = [str(arg) for arg in args]
    print("+", *command, flush=True)
    with log.open("wb") as stream:
        result = subprocess.run(command, cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT,
                                timeout=900, **kwargs)
    text = log.read_text("utf-8", errors="replace")
    if result.returncode:
        raise SystemExit(f"{text[-2000:]}\nFailed ({result.returncode}): see {log}")
    return text


def native(triple, abi, offline):
    build = (["pwsh", "-NoProfile", "-File", "scripts/dev/build.ps1"] if WINDOWS
             else ["bash", "scripts/dev/build.sh"])
    log = run(OUT / f"{abi}.log", *build, "-p", "examples/mobile_demo", "--target", triple,
              "--message-format", "json", *offline,
              env=dict(os.environ, MCPP_COMPILE_COMMANDS=str(OUT / f"{abi}-commands.json")))
    # Never choose the newest file in target/: it may have a different SDK or profile.
    events = (json.loads(line) for line in log.splitlines() if line.startswith("{"))
    data, = (event["data"] for event in events if event.get("kind") == "mcpp.build")
    library = library_path(data, triple)
    db = json.loads(Path(data["compileDatabase"]).read_text("utf-8"))
    compiler = next(Path(unit["arguments"][0]) for unit in db
                    if Path(unit["file"]).resolve() == APP / "probe_jni.cpp")
    readelf = compiler.with_name("llvm-readelf" + compiler.suffix)
    report = run(OUT / f"{abi}-elf.log", readelf, "-h", "-l", "-d", "-n", "--dyn-syms",
                 "--wide", library)
    check_elf(report, abi)
    dest = OUT / "jniLibs" / abi / LIBRARY
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(library, dest)
    ndk = next(parent for parent in compiler.parents if (parent / "source.properties").is_file())
    return ndk


def stage_libraries(offline):
    # Both ABIs must come from one NDK. Ship the notices from that same payload.
    roots = {native(triple, abi, offline) for triple, abi in ABIS.items()}
    if len(roots) != 1:
        raise ValueError(f"Different NDKs for the two ABIs: {roots}")
    ndk = roots.pop()
    shutil.copyfile(ndk / "source.properties", OUT / "ndk.properties")
    notices = OUT / "assets/licenses/android-ndk"
    notices.mkdir(parents=True, exist_ok=True)
    for name in ("NOTICE", "NOTICE.toolchain"):
        shutil.copyfile(ndk / name, notices / name)
    return {abi: (OUT / "jniLibs" / abi / LIBRARY).read_bytes() for abi in ABIS.values()}


def launch(adb, serial):
    token = secrets.randbelow(2**31 - 1) + 1
    directory = OUT / "launches" / str(token)
    directory.mkdir(parents=True)

    def device(name, *args):
        return run(directory / f"{name}.log", adb, "-s", serial, *args)

    for prop in ("ro.build.fingerprint", "ro.product.cpu.abi", "ro.kernel.qemu"):
        device(prop, "shell", "getprop", prop)
    install = device("install", "install", "-r", APK)
    if "Success" not in install.splitlines():
        raise SystemExit(f"Install failed: {install}")
    start = device("start", "shell", "am", "start", "-S", "-W", "-n",
                   "org.cgpui.probe/.ProbeActivity", "--ei", "probeRun", token)
    if "Status: ok" not in start:
        raise SystemExit(f"Launch failed: {start}")
    for _ in range(20):
        log = device("result", "logcat", "-d", "-v", "raw", "-s", "CGPUIProbe:I")
        if f"run={token} " in log:
            break
        time.sleep(0.25)
    print(serial, launch_result(log, token))
    shutil.copyfile(OUT / "SHA256SUMS", directory / "SHA256SUMS")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--gradle", default="gradle", help="Gradle 8.10.2 executable")
    parser.add_argument("--offline", action="store_true")
    parser.add_argument("--serial", action="append", default=[], help="install and cold start (repeatable)")
    args = parser.parse_args()
    sdk = os.getenv("ANDROID_HOME") or os.getenv("ANDROID_SDK_ROOT")
    if not sdk or not shutil.which(args.gradle):
        parser.error("set ANDROID_HOME and provide --gradle or put Gradle on PATH")
    tools = Path(sdk) / "build-tools/35.0.0"
    offline = ["--offline"] if args.offline else []
    OUT.mkdir(parents=True, exist_ok=True)
    run(OUT / "revision.log", "git", "rev-parse", "HEAD")
    run(OUT / "status.log", "git", "status", "--short", "-uall")
    libs = stage_libraries(offline)
    run(OUT / "gradle-version.log", args.gradle, "--version")
    run(OUT / "gradle.log", args.gradle, "-p", APP, "--project-cache-dir", OUT / "gradle-cache",
        *offline, "assembleDebug")
    check_apk(APK, libs)
    run(OUT / "alignment.log", tools / "zipalign", "-c", "-P", "16", "-v", "4", APK)
    run(OUT / "signature.log", tools / ("apksigner.bat" if WINDOWS else "apksigner"),
        "verify", "--verbose", APK)
    files = [APK, *(OUT / "jniLibs" / abi / LIBRARY for abi in libs)]
    sums = "".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(OUT).as_posix()}\n"
                   for p in files)
    (OUT / "SHA256SUMS").write_text(sums, "utf-8")
    print(sums, APK)
    for serial in args.serial:
        launch(Path(sdk) / "platform-tools/adb", serial)


if __name__ == "__main__":
    main()
