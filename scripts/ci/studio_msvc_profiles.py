"""Compare clean desktop Release, /O1, /Gw and /GL + /LTCG builds from one Windows source snapshot."""
import argparse
import os
from pathlib import Path
import subprocess

from size_tools import studio_maps, studio_msvc_compare as comparison, studio_msvc_playback
from size_tools.studio_msvc_build import build
from size_tools.studio_msvc_costs import collect
from size_tools.studio_msvc_evidence import inspect, tool_ids
from size_tools.studio_msvc_files import digest, save
from size_tools.studio_msvc_matrix import check_files
from size_tools.studio_msvc_source import MEMBERS, PROFILES, destination, prepare
from size_tools.studio_msvc_timing import SAMPLES
from size_tools.svg_native import fixtures


def run(output, *, configure=False, runtime=False, timing=None, link_costs=False, text_ranges=False,
        scratch_build=None):
    if text_ranges and not link_costs:
        raise ValueError('--text-ranges requires --link-costs')
    if os.name != 'nt' or (configure and (runtime or link_costs)):
        raise ValueError('Use Windows x64; --runtime and --link-costs require actual builds')
    if timing is not None and (not runtime or timing not in SAMPLES):
        raise ValueError('Timing requires --runtime and a known sample count')
    folder = destination(output, scratch_build)
    linker = studio_maps.preflight(folder)
    tools = tool_ids(linker)
    if runtime:
        fixtures()
    identity = prepare(folder, scratch_build=scratch_build)
    runs, images, evidence = {}, {}, {}
    for profile in PROFILES:
        print('Configuring' if configure else 'Building', profile, flush=True)
        receipt = build(folder, identity, profile, configure=configure)
        row = inspect(folder, identity, profile, receipt, linker, configure=configure)
        if tools != row['tools_sha256']:
            raise ValueError('Changed MSVC tools')
        runs[profile] = row
        if not configure:
            images[profile] = comparison.stage(folder, profile, row, linker)
        path = folder / profile / 'verified.json'
        evidence[path] = save(path, row)
        print(profile, 'commands', row['languages'], 'targets', len(row['links_sha256']),
              'selected objects', row['unique_objects'], flush=True)
    for profile, row in runs.items():
        current = inspect(folder, identity, profile, row['build'], linker, configure=configure)
        if row != current:
            raise ValueError(f'Build evidence changed during comparison: {profile}')
    if any(digest(path) != expected for path, expected in evidence.items()):
        raise ValueError('Changed profile report')
    report = dict(members=MEMBERS, runs=runs, configure_only=configure, release_accepted=False)
    if configure:
        comparison.paired(runs, configure=True)
        save(folder / 'configuration.json', dict(report, schema='cgpui.studio.msvc-configuration.v1'))
        print('Configuration only: no build, size or runtime evidence')
        return
    programs = comparison.compare(runs, images)
    staging = folder / 'windows'
    check_files(staging, programs, modes=PROFILES)
    path = folder / 'profiles.json'
    checksum = save(path, dict(report, schema='cgpui.studio.msvc-profiles.v1',
                               package=comparison.PACKAGE, programs=programs))
    for name, group in programs.items():
        print(name, 'EXE bytes', *(item['exe_bytes'] for item in group.values()), flush=True)
    if link_costs:
        collect(folder, runs, linker, programs, checksum, text_ranges=text_ranges)
    if runtime:
        studio_msvc_playback.playback(folder, programs, path, checksum, timing)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('output', type=Path, help='new directory under build/, or trial name with --scratch-build')
    parser.add_argument('--scratch-build', type=Path, help='existing absolute build/ on a local disk outside the repo')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--configure-only', action='store_true', help='inspect four mcpp configuration graphs only')
    mode.add_argument('--runtime', action='store_true', help='also run DX12/Vulkan and muted media playback')
    parser.add_argument('--link-costs', action='store_true', help='measure diagnostic /MAP replays and linker peaks')
    parser.add_argument('--text-ranges', action='store_true', help='with --link-costs: classify PE x64 code ranges')
    parser.add_argument('--timing', choices=SAMPLES, help='with --runtime: add 4 or 32 timing rounds')
    args = parser.parse_args(argv)
    if args.timing and not args.runtime:
        parser.error('--timing requires --runtime')
    try:
        run(args.output, configure=args.configure_only, runtime=args.runtime, timing=args.timing,
            link_costs=args.link_costs, text_ranges=args.text_ranges, scratch_build=args.scratch_build)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
