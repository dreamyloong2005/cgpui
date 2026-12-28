"""Interleaved Studio process launches, not cold file caches or display latency."""
from pathlib import Path
import re
import subprocess
import time

from . import studio_timing
from .studio_timing import summarize
from .studio_elf_environment import unchanged
from .studio_elf_inputs import PROGRAM


def _check(exe, sha256, expected=PROGRAM):
    studio_timing._check(exe, sha256, expected)


def _stamp():
    return time.clock_gettime_ns(time.CLOCK_MONOTONIC)


def _one(exe, sha256, env, log):
    _check(exe, sha256)
    errors = log.with_suffix('.err')
    with log.open('xb') as out, errors.open('xb') as err:
        start = _stamp()
        status = subprocess.run([exe], cwd=exe.parent, env=env, stdout=out, stderr=err, timeout=90)
        end = _stamp()
    _check(exe, sha256)
    marker = re.fullmatch(rb'studio-first-frame-v1 ([1-9][0-9]{0,18})\n', log.read_bytes())
    if status.returncode or errors.stat().st_size or not marker:
        raise ValueError(f'Failed Studio launch or invalid first-frame marker: {log}')
    present = int(marker[1])
    if not 0 < start < present < end:
        raise ValueError(f'First-frame timestamp outside parent CLOCK_MONOTONIC interval: {log}')
    return dict(log=log.name, start_ns=start, present_ns=present, end_ns=end, launch_to_present_ns=present - start)


def interleave(programs, folder, samples, expected, run, settings=None):
    check = (lambda: unchanged(settings)) if settings is not None else None
    return studio_timing.interleave(programs, folder, samples, expected, run, check_host=check, create_home=True)


def measure(programs: dict[str, tuple[Path, str]], folder: Path, system: str, samples: int, *, settings=None) -> dict:
    from .studio_elf_runtime import environment

    env = dict(environment(system, folder.absolute() / 'home'),
               CGPUI_EXIT_AFTER_FIRST_FRAME='1', CGPUI_STUDIO_FIRST_FRAME='1')
    runs = interleave(programs, folder, samples, PROGRAM, lambda exe, sha, log: _one(exe, sha, env, log), settings)
    variants, review = summarize(programs, runs, 'launch_to_present_ns', 'ns')
    for name, (_, sha256) in programs.items():
        variants[name]['sha256'] = sha256
    return dict(baseline=next(iter(programs)), system=system, clock='CLOCK_MONOTONIC', unit='ns', warmup=1,
                samples=samples, short_run=samples < 30, runs=runs, variants=variants, review=review,
                limitations=['Process launch to first frame callback, not display or hardware acceptance.',
                             'Shared warm HOME and file caches. No PDF inputs. Review flags are diagnostic.'])
