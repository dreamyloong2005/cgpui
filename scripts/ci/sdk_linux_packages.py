"""Native package names and installed versions for the Linux x86-64 SDK."""

import re
import shutil
import subprocess


_ARCH = ("harfbuzz", "freetype2", "fontconfig", "wayland", "libxkbcommon",
         "dbus", "vulkan-icd-loader", "libxml2")
_DEBIAN = ("libharfbuzz-dev", "libfreetype-dev", "libfontconfig-dev", "libwayland-dev",
           "libxkbcommon-dev", "libdbus-1-dev", "libvulkan-dev", "libxml2-dev")
_FORMAT = r"-f=${Package}\t${db:Status-Status}\t${Version}\n"
_MISSING = "not installed"


def _version(tool: str, package: str, debian: bool) -> str:
    # Ignore foreign architectures on multiarch Debian hosts. A package
    # retaining configuration files can have a version without being installed.
    args = ["-W", _FORMAT, package + ":amd64"] if debian else ["-Q", package]
    result = subprocess.run([tool, *args], capture_output=True, text=True, timeout=15)
    if result.returncode == 1 and not result.stdout.strip():
        return _MISSING
    if result.returncode:
        raise SystemExit(f"{tool}: query failed for {package} (exit {result.returncode})")
    fields = result.stdout.rstrip("\n").split("\t") if debian else result.stdout.split()
    if len(fields) != (3 if debian else 2) or fields[0] != package:
        raise SystemExit(f"{tool}: unexpected package record for {package}")
    if debian and fields[1] != "installed":
        return _MISSING
    if not re.fullmatch(r"[0-9][0-9A-Za-z.+:~_-]*", fields[-1]):
        raise SystemExit(f"{tool}: invalid version for {package}")
    return fields[-1]


def linux_package_versions() -> dict[str, str]:
    """Preserve the schema-4 package-to-version table and Arch package keys."""
    if pacman := shutil.which("pacman"):
        return {name: _version(pacman, name, False) for name in _ARCH}
    dpkg = shutil.which("dpkg-query")
    if not dpkg:
        raise SystemExit("Linux SDK package provenance requires pacman or dpkg-query")
    versions = {}
    for name in _DEBIAN:
        version = _version(dpkg, name, True)
        # Ubuntu's older development package predates libfontconfig-dev.
        if name == "libfontconfig-dev" and version == _MISSING:
            legacy = _version(dpkg, "libfontconfig1-dev", True)
            if legacy != _MISSING:
                name, version = "libfontconfig1-dev", legacy
        versions[name] = version
    return versions
