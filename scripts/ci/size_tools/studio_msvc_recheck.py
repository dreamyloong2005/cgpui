"""Reconstruct the four-profile comparison from a trusted local build, never from size rows alone."""
from hashlib import sha256
import json

from . import studio_msvc_compare as comparison
from .studio_msvc_evidence import fingerprint, inspect
from .studio_msvc_files import digest, read, save, write
from .studio_msvc_matrix import check_files
from .studio_msvc_source import MEMBERS, PROFILES


def reinspect(folder, checksum, linker):
    path = folder / 'profiles.json'
    raw = read(path)
    if sha256(raw).hexdigest() != checksum:
        raise ValueError('Expected the previously recorded profiles.json SHA-256')
    report = json.loads(raw)
    if (report['schema'] != 'cgpui.studio.msvc-profiles.v1' or report['configure_only'] is not False
            or report['release_accepted'] is not False or report['members'] != list(MEMBERS)
            or report['package'] != comparison.PACKAGE or set(report['runs']) != set(PROFILES)):
        raise ValueError('Expected a complete, compatible four-profile build')
    identity = digest(folder / 'inputs.json')
    runs, images = {}, {}
    for profile in PROFILES:
        expected = report['runs'][profile]
        build = expected['build']
        if build['source_sha256'] != identity or 'ninja_log_sha256' not in build:
            raise ValueError('Changed inputs or missing Ninja log pin')
        row = inspect(folder, identity, profile, build, linker, configure=False)
        verified = json.loads(read(folder / profile / 'verified.json'))
        if not fingerprint(row) == fingerprint(expected) == fingerprint(verified):
            raise ValueError(f'Changed build evidence: {profile}')
        runs[profile] = row
        images[profile] = comparison.stage(folder, profile, row, linker, verify_existing=True)
    programs = comparison.compare(runs, images)
    check_files(folder / 'windows', programs, modes=PROFILES)
    if fingerprint(programs) != fingerprint(report['programs']) or digest(path) != checksum:
        raise ValueError('Changed Windows profiles or program comparison')
    return runs, programs


def restage(folder, output, programs, checksum):
    """Copy exactly the validated EXEs, not prior run logs, symbol files or DLLs."""
    for name, variants in programs.items():
        for profile, entry in variants.items():
            relative = f'windows/{profile}/{name}.exe'
            raw = read(folder / relative)
            if sha256(raw).hexdigest() != entry['exe_sha256']:
                raise ValueError(f'Changed before restaging: {relative}')
            write(output / relative, raw)
    check_files(output / 'windows', programs, modes=PROFILES)
    if digest(folder / 'profiles.json') != checksum:
        raise ValueError('Changed profiles during restaging')
    save(output / 'recheck.json', dict(schema='cgpui.studio.msvc-recheck.v1', profiles_sha256=checksum,
                                      release_accepted=False, programs=len(programs), profiles=list(PROFILES)))
