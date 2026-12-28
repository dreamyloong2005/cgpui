"""Interleave only freshly validated, like-for-like Studio outputs; never approve a baseline."""
import json
import platform

from . import studio_elf_scenarios, studio_elf_timing
from .studio_elf_bundle import resources
from .studio_elf_environment import snapshot, unchanged
from .studio_elf_matrix import programs, sizes
from .studio_elf_source import write
from .studio_elf_stack import debugger_version


def save(path, result):
    write(path, json.dumps(result, allow_nan=False, indent=2).encode('utf8'))


def report(runs, systems):
    host = dict(kernel=platform.release(), libc=platform.libc_ver(), gdb=debugger_version())
    limits = ['Release comparison includes C++ path remapping; no change to checkout profiles.',
              'Unsigned single executable; system dependencies are not included in the ZIP.',
              'Local PDF inputs only. Redistribution and runtime-loaded dependency closure not reviewed.',
              'Host system with isolated child environments, not a clean deployment machine.',
              'First-frame smoke and injected companion scenarios, not physical device acceptance.',
              'Audio not authorized; media playback excluded. Paint stack from a live test, not a crash dump.']
    return dict(schema='cgpui.studio-linux/v1', status='experiment_only', baseline='not_approved',
                host=host, backend='vulkan', systems=systems, runs=runs, limitations=limits)


def benchmark(directory, runs, systems, pdfium, document, launches, scenarios):
    apps, drivers = programs(directory, runs, systems)
    expected = runs['o2']['variants']['gc']['bundle']['resources']
    result = report(runs, systems)
    settings = result['host']['timing_settings'] = snapshot()
    result.update(schema='cgpui.studio-linux-matrix/v1', summary=sizes(runs), timings={})
    result['limitations'].extend([
        'One build per profile. Not the independent repeatability experiment.',
        'File caches are warm. No GPU timestamps, physical input, power control or display latency.',
        'Probe identifies adapter and scale separately. Startup samples have no per-process adapter trace.',
        'LTO native partitions are not attributed to individual packages.',
        'P95 growth over 5% prompts review; absence of a flag is not a performance pass.'])
    for system in systems:
        if resources(pdfium, document) != expected:
            raise ValueError('Changed scenario inputs')
        unchanged(settings)
        print(f'Launch trials: {system}', flush=True)
        startup = studio_elf_timing.measure(apps, directory / f'launch-{system}', system, launches,
                                            settings=settings)
        unchanged(settings)
        save(directory / f'launch-{system}.json', startup)
        print(f'Scenario trials: {system}', flush=True)
        device = runs['baseline']['runtime']['cases'][system]['device']
        stages = studio_elf_scenarios.measure(drivers, directory / f'scenario-{system}', system, scenarios,
                                             pdfium, document, device, expected=expected, settings=settings)
        if stages['resources'] != expected or resources(pdfium, document) != expected:
            raise ValueError('Changed scenario inputs')
        unchanged(settings)
        save(directory / f'scenario-{system}.json', stages)
        result['timings'][system] = dict(startup=startup, stages=stages)
    return result
