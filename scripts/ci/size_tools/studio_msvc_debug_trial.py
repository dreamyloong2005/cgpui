"""Read-only input checks shared by the separate PDB and exception experiments."""
import argparse
from contextlib import contextmanager
from dataclasses import dataclass
import os
from pathlib import Path
import shutil

from . import studio_maps, studio_msvc_debug_pair as pair
from .build import ROOT
from .studio_msvc_codeview import check_objects
from .studio_msvc_files import digest
from .studio_msvc_scratch import siblings


@dataclass
class Trial:
    matched: pair.Pair
    folder: Path
    source: Path
    linker: Path
    tool: Path
    evidence: dict


@contextmanager
def verified(trial, compiled, output, profiles_sha, build_sha, scratch_build):
    if os.name != 'nt' or any(os.getenv(k) for k in ('CL', '_CL_', 'LINK', '_LINK_')):
        raise ValueError('Use a native Windows x64 developer shell without flag overrides')
    original, folder = siblings(ROOT, trial, output, scratch_build)
    debug, _ = siblings(ROOT, compiled, output, scratch_build)
    if original == debug:
        raise ValueError('Use a separate CodeView build')
    linker = studio_maps.preflight(folder)
    path = shutil.which('llvm-symbolizer.exe')
    if not path:
        raise ValueError('llvm-symbolizer.exe is required for PDB verification')
    tool = Path(path).resolve(strict=True)
    tool_hash = digest(tool)
    matched = pair.match(original, debug, profiles_sha, build_sha, linker)
    records = check_objects(matched.directory, matched.records)
    if not records['objects_with_lines']:
        raise ValueError('No CodeView lines found in the linked objects')
    print('Matched original inputs and /Z7', records, flush=True)
    evidence = dict(profiles_sha256=profiles_sha, verified_sha256=build_sha,
                    symbolizer_sha256=tool_hash, codeview=records, release_accepted=False)
    yield Trial(matched, folder, debug / 'source', linker, tool, evidence)
    pair.unchanged(matched, original, debug, profiles_sha, build_sha, linker)
    if digest(tool) != tool_hash:
        raise ValueError('Changed symbolizer during PDB verification')


def parser(description):
    arguments = argparse.ArgumentParser(description=description, allow_abbrev=False)
    arguments.add_argument('trial', type=Path, help='original four-profile build name under build/')
    arguments.add_argument('compiled', type=Path, help='separate ship-lines build name')
    arguments.add_argument('output', type=Path, help='new sibling directory name')
    arguments.add_argument('--profiles-sha256', required=True, help='pinned profiles.json digest')
    arguments.add_argument('--build-sha256', required=True, help='pinned ship-lines/verified.json digest')
    arguments.add_argument('--scratch-build', type=Path, help='existing absolute external build/ directory')
    return arguments
