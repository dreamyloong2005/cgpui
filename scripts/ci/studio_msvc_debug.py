"""Recompile the original Windows B2 inputs with /O2 /Z7, without running a desktop application."""
import argparse
import os
from pathlib import Path
import subprocess

from size_tools import studio_maps
from size_tools.build import ROOT
from size_tools.studio_msvc_build import build
from size_tools.studio_msvc_debug_source import prepare
from size_tools.studio_msvc_evidence import inspect, tool_ids
from size_tools.studio_msvc_files import save
from size_tools.studio_msvc_scratch import siblings
from size_tools.studio_msvc_source import LINES


def run(trial, output, identity, *, scratch_build=None, configure=False):
    if os.name != 'nt':
        raise ValueError('Use native Windows x64')
    original, folder = siblings(ROOT, trial, output, scratch_build)
    linker = studio_maps.preflight(folder)
    tools = tool_ids(linker)
    source = prepare(original, folder, identity)
    print('Configuring' if configure else 'Building', LINES, source, flush=True)
    receipt = build(folder, source, LINES, configure=configure)
    row = inspect(folder, source, LINES, receipt, linker, configure=configure)
    if row['tools_sha256'] != tools:
        raise ValueError('Changed MSVC tools')
    name = 'configuration.json' if configure else 'verified.json'
    stamp = save(folder / LINES / name, row)
    print('Verified', row['languages'], 'targets', len(row['links_sha256']), 'objects', row['unique_objects'])
    print(name, stamp, 'No PDB, source-line or stack claim')
    return stamp


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('trial', type=Path, help='trusted original build name directly under build/')
    parser.add_argument('output', type=Path, help='new sibling name')
    parser.add_argument('--inputs-sha256', required=True, help='previously pinned original inputs.json digest')
    parser.add_argument('--scratch-build', type=Path, help='existing absolute external build/ directory')
    parser.add_argument('--configure-only', action='store_true', help='check the graph without compiling')
    args = parser.parse_args(argv)
    try:
        run(args.trial, args.output, args.inputs_sha256, scratch_build=args.scratch_build,
            configure=args.configure_only)
    except (KeyError, TypeError, OSError, ValueError, subprocess.SubprocessError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
