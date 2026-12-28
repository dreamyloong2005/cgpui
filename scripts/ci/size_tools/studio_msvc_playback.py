"""Publish B2 playback and timings against the original full-build evidence."""
from . import studio_msvc_runtime
from .studio_msvc_files import digest, save
from .studio_msvc_matrix import check_files
from .studio_msvc_source import PROFILES
from .studio_msvc_timing import measure


def playback(folder, programs, path, checksum, timing):
    staging = folder / 'windows'
    check_files(staging, programs, modes=PROFILES)
    if digest(path) != checksum:
        raise ValueError('Changed profiles report before playback')
    tests = studio_msvc_runtime.verify_runtime(staging, programs)
    check_files(staging, programs, modes=PROFILES)
    if digest(path) != checksum:
        raise ValueError('Changed profiles report during playback')
    log = folder / 'runtime.json'
    runtime_sha = save(log, dict(tests, schema='cgpui.studio.msvc-profile-runtime.v1',
                                 profiles_sha256=checksum))
    if timing:
        times = measure(staging, programs, tests, timing)
        if digest(path) != checksum or digest(log) != runtime_sha:
            raise ValueError('Changed Windows evidence during timing')
        save(folder / 'timing.json', dict(times, schema='cgpui.studio.msvc-profile-timing.v1',
                                          profiles_sha256=checksum, runtime_sha256=runtime_sha))
