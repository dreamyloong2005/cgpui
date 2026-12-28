"""Recheck a trusted local Windows B2 build and optionally rerun diagnostics or desktop probes."""
import argparse
import os
from pathlib import Path
import subprocess

from size_tools import studio_maps
from size_tools.build import ROOT
from size_tools.studio_msvc_costs import collect
from size_tools.studio_msvc_playback import playback
from size_tools.studio_msvc_recheck import reinspect, restage
from size_tools.studio_msvc_scratch import siblings
from size_tools.studio_msvc_timing import SAMPLES
from size_tools.svg_native import fixtures


def run(trial, output, checksum, *, scratch_build=None, runtime=False, timing=None,
        link_costs=False, text_ranges=False):
    if os.name != 'nt' or (timing is not None and (not runtime or timing not in SAMPLES)):
        raise ValueError('Use Windows x64; --timing requires --runtime')
    if text_ranges and not link_costs:
        raise ValueError('--text-ranges requires --link-costs')
    folder, out = siblings(ROOT, trial, output, scratch_build)
    linker = studio_maps.preflight(out)
    if runtime:
        fixtures()
    runs, programs = reinspect(folder, checksum, linker)
    if link_costs:
        collect(folder, runs, linker, programs, checksum, text_ranges=text_ranges, diagnostics=out)
    else:
        out.mkdir()
    restage(folder, out, programs, checksum)
    print('Rechecked and restaged', len(runs), 'profiles of', len(programs), 'programs', flush=True)
    if runtime:
        playback(out, programs, folder / 'profiles.json', checksum, timing)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('trial', type=Path, help='existing full trial name under build/')
    parser.add_argument('output', type=Path, help='new sibling name for this recheck')
    parser.add_argument('--profiles-sha256', required=True, help='previously recorded profiles.json digest')
    parser.add_argument('--scratch-build', type=Path, help='same external build/ directory used by the trial')
    parser.add_argument('--link-costs', action='store_true', help='redo all 56 independent MAP links')
    parser.add_argument('--text-ranges', action='store_true', help='with --link-costs: classify x64 code ranges')
    parser.add_argument('--runtime', action='store_true', help='launch only restaged originals on DX12 and Vulkan')
    parser.add_argument('--timing', choices=SAMPLES, help='with --runtime: add 4 or 32 timing rounds')
    args = parser.parse_args(argv)
    try:
        run(args.trial, args.output, args.profiles_sha256, scratch_build=args.scratch_build,
            runtime=args.runtime, timing=args.timing, link_costs=args.link_costs, text_ranges=args.text_ranges)
    except (KeyError, TypeError, OSError, ValueError, subprocess.SubprocessError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
