"""Source selection shared by the isolated ELF and MSVC Studio builds."""
from pathlib import Path
import re

TREES = ('src', 'include', 'examples', 'tests', 'packages', 'third_party')


def selected(name, required):
    path = Path(name)
    if (not path.parts or path.anchor or path.as_posix() != name
            or set(path.parts) & {'..', 'target', 'build', '.git', '.mcpp'}):
        return False
    if name in required:
        return True
    return (path.parts[0] in TREES and (path.name in ('build.mcpp', 'mcpp.toml') or
            re.fullmatch(r'[\w-]+\.(?:cpp|mm|hpp|c|h|inc|slang|metal)', path.name))
            and not re.search(r'credential|secret|password|private[-_]key|api[-_]?key|auth[-_]token', name, re.I))
