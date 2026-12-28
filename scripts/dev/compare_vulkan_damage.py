"""Recompute both P6 campaigns from their logs. No native process or GPU access."""
import argparse
import json
from pathlib import Path
import sys

if __package__:
    from .benchmark_evidence import completed_log, read as _read, same as _same
    from . import measure_vulkan_damage as driver
    from .vulkan_damage_samples import COMMON
    from .vulkan_damage_workload import PHASES
else:
    from benchmark_evidence import completed_log, read as _read, same as _same
    import measure_vulkan_damage as driver
    from vulkan_damage_samples import COMMON
    from vulkan_damage_workload import PHASES


def _replay(root, probe, commands, plain):
    inputs = _read(root / 'inputs.json')
    mixed = 'mixed' in inputs
    if mixed:
        _same(1, inputs['mixed'], 'mixed workload')
    order = inputs['order']
    if not isinstance(order, list) or not 13 <= len(order) <= 61 or (len(order) - 1) % 4:
        raise ValueError('Incomplete campaign')
    sequence = driver.plain.ORDER if plain else driver.ABBA
    expected = ['verify', *(sequence * ((len(order) - 1) // 4))]
    _same(expected, order, 'launch order')
    _same('plain' if plain else 'profiled', inputs['timing'], 'timing path')
    _same(driver.identity(probe), inputs['binary'], 'binary')
    _same(driver.build_record(commands, untraced=plain, mixed=mixed), inputs['build'], 'compilation database')
    driver.host.admit(inputs['host'])
    runs, receipts = [], []
    for i, mode in enumerate(expected):
        receipt, data = completed_log(root, i, mode, inputs['host'])
        receipts.append(receipt)
        runs.append(driver.parse_run(data, mode, plain, mixed=mixed))
    summarize = driver.plain.summarize if plain else driver.summarize
    summary = summarize(runs[0], runs[1:])
    _same(dict(inputs=inputs, evidence=receipts, summary=summary), _read(root / 'report.json'), 'report')
    return inputs, summary


def compare(probe, commands, profiled, plain):
    probe, commands = probe.resolve(strict=True), commands.resolve(strict=True)
    left, traced = _replay(profiled, probe, commands, False)
    right, control = _replay(plain, probe, commands, True)
    _same('mixed' in left, 'mixed' in right, 'workload')
    for key in ('host', 'environment', 'binary'):
        _same(left[key], right[key], key)
    _same(left['build']['database'], right['build']['database'], 'build')
    _same(traced['paired']['pairs'], control['paired']['pairs'], 'pair count')
    for key in COMMON | {'frames', 'warmup'}:
        _same(traced['identity'][key], control['identity'][key], key)

    # Pair only *within* each campaign. Acquisition and scheduling are
    # independent: no per-frame subtraction and no estimate of GPU savings.
    def results(summary, mode, reduced):
        metrics = summary['paired']['metrics']
        prefixes = ('wall_', 'interval_', 'long_interval_')
        names = [key for key in metrics if key.startswith(prefixes)
                 or any(key.removeprefix(kind + '_').startswith(prefixes) for kind in PHASES)]
        return dict(return_deltas={key: metrics[key] for key in names},
                    reduced_frames=summary['modes'][mode][reduced],
                    full_frames=[summary['identity']['frames'] - p['metrics'][reduced]
                                 for p in summary['processes'] if p['mode'] == mode])
    return dict(binary=left['binary'], database=left['build']['database'], host=left['host'],
                environment=left['environment'], pairs=traced['paired']['pairs'],
                profiled_identity=traced['identity'], plain_identity=control['identity'],
                profiled=results(traced, 'partial', 'partial_frames'),
                plain=results(control, 'plain-partial', 'reduced_frames'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('probe', 'commands', 'profiled', 'plain'):
        parser.add_argument(name, type=Path)
    try:
        print(json.dumps(compare(**vars(parser.parse_args())), allow_nan=False, indent=2))
    except (ValueError, TypeError, KeyError, OSError) as exc:
        print(f'Invalid damage comparison: {exc}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
