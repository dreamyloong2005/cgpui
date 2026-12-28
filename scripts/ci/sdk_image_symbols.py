"""Check public decoder definitions in every base SDK archive, not just linked members."""

from pathlib import Path
import re
import subprocess


_STB = ("stbi_load_gif_from_memory", "stbi_load_from_memory", "stbi_image_free")
_CPP = ("decode_image", "decode_gif", "detect_encoded_image_format")


def _command(platform, compiler):
    if platform == "windows":
        if not compiler or Path(compiler).name.lower() != "cl.exe":
            raise ValueError("Expected the SDK's MSVC compiler path")
        return [Path(compiler).with_name("link.exe"), "/dump", "/nologo", "/linkermember:1"]
    if platform == "linux":
        return ["nm", "-g", "--defined-only"]
    if platform == "macos":
        return ["xcrun", "nm", "-gU"]
    raise ValueError(f"Unknown SDK platform: {platform}")


def _identify(symbol, platform):
    if platform == "macos":
        if not symbol.startswith("_"):
            return None
        symbol = symbol[1:]
    if symbol in _STB:
        return symbol
    # Match the complete namespace and function name, not references inside
    # other mangled names. The span parameter's spelling depends on the STL.
    for name in _CPP:
        detail = name == "detect_encoded_image_format"
        if platform == "windows":
            prefix = f"?{name}@" + ("detail@" if detail else "") + "cgpui@@YA"
        else:
            prefix = "_ZN5cgpui" + ("6detail" if detail else "") + f"{len(name)}{name}E"
        if symbol.startswith(prefix) and len(symbol) > len(prefix) and "." not in symbol:
            return name
    return None


def _definitions(output, platform, archive):
    # LINK's first linker member lists archive offsets and public names;
    # nm prints value, type and external name. Ignore localized headers.
    windows = platform == "windows"
    rows = 0
    for line in output.splitlines():
        fields = line.split()
        if len(fields) != (2 if windows else 3) or not re.fullmatch(rb"[0-9a-fA-F]+", fields[0]):
            continue
        if not windows and fields[1] in (b"U", b"u", b"t"):
            continue
        rows += 1
        name = _identify(fields[-1].decode("ascii", "replace"), platform)
        if name:
            if not windows and fields[1] != b"T":
                raise ValueError(f"{archive}: expected an external text definition for {name}")
            yield name
    if not rows:
        raise ValueError(f"{archive}: no external symbols found")


def check_symbols(sdk: Path, paths: list[str], platform: str, compiler: str | None = None) -> dict:
    """Return symbol -> relative archive for the validated embedded or split graph."""
    command = _command(platform, compiler)
    template = "lib/cgpui_{}.lib" if platform == "windows" else "lib/libcgpui_{}.a"
    renderer, codec = template.format("renderer"), template.format("image_codec")
    owner = codec if codec in paths else renderer
    expected = dict.fromkeys(_STB + _CPP, owner)
    expected["decode_gif"] = renderer
    found = {name: [] for name in expected}
    for path in paths:
        output = subprocess.check_output([*command, sdk / path], timeout=60)
        for name in _definitions(output, platform, path):
            found[name].append(path)
    # Do not collapse duplicate definitions in distinct members of one archive.
    for name, archive in expected.items():
        if found[name] != [archive]:
            raise ValueError(f"{name}: expected one definition in {archive}, got {found[name]}")
    return expected
