"""Interleave complete Linux Studio probes; time only the stages before readback."""
from pathlib import Path

from .studio_elf_bundle import resources
from .studio_elf_inputs import DRIVER
from .studio_elf_timing import interleave
from .studio_timing import METRICS, stages, summarize


def measure(drivers: dict[str, tuple[Path, str]], folder: Path, system: str, samples: int,
            pdfium: Path, document: Path, device: dict, *, expected=None, settings=None) -> dict:
    from .studio_elf_runtime import environment, launch, probe

    env = dict(environment(system, folder.absolute() / 'home'),
               CGPUI_PDFIUM=str(pdfium), CGPUI_PDF_FIXTURE=str(document))
    inputs = resources(pdfium, document)
    if expected is not None and inputs != expected:
        raise ValueError('Scenario inputs differ from the assessed package')

    def run(exe, sha256, log):
        if resources(pdfium, document) != inputs:
            raise ValueError('Changed Studio scenario inputs before launch')
        text = launch(exe, sha256, ['vulkan', '--system', system], env, log)
        if resources(pdfium, document) != inputs:
            raise ValueError(f'Changed Studio scenario inputs during {log}')
        if probe(text, system) != device:
            raise ValueError(f'Inconsistent Studio scenario device or scale: {log}')
        return dict(log=log.name, **stages(text))

    runs = interleave(drivers, folder, samples, DRIVER, run, settings)
    variants = {name: dict(sha256=sha256) for name, (_, sha256) in drivers.items()}
    review = []
    for metric in METRICS:
        stats, flagged = summarize(drivers, runs, metric, 'ms')
        for name, result in stats.items():
            variants[name][metric] = result
        review.extend(f'{name}.{metric}' for name in flagged)
    return dict(baseline=next(iter(drivers)), system=system, device=device, unit='ms', injected_scenario=True,
                warmup=1, samples=samples, short_run=samples < 30, resources=inputs, runs=runs,
                variants=variants, review=review,
                limitations=['Injected input; no physical interaction or display latency acceptance.',
                             'First data starts before app.run, not at process creation. Other stages start at dispatch.',
                             'Media playback, readback, whole-run and exit durations excluded. Diagnostic only.'])
