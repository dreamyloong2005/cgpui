"""Common AB/BA launch order, binary checks and statistics for chart probes."""
import hashlib
from statistics import median


def metric(points):
    """Keep zero baselines in the sample and suppress undefined changes."""
    changes = [(b / a - 1) * 100 for a, b in points if a]
    return {
        "medians": [median(values) for values in zip(*points)],
        "median_change": median(changes) if len(changes) == len(points) else None,
        "wins": sum(b < a for a, b in points),
    }


def identity(path):
    return byte_identity(path, path.read_bytes())


def byte_identity(path, data):
    return {"name": path.name, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}


def interleave(baseline, candidate, count, run, compare):
    return _measure((baseline, candidate), count, run, compare)


def interleave_modes(binary, modes, count, run, compare):
    """Compare two distinct workloads of exactly one binary."""
    if len(modes) != 2 or modes[0] == modes[1]:
        raise ValueError("expected two distinct modes")
    result = _measure((binary,), count, run, compare, tuple(modes))
    result["modes"] = list(modes)
    return result


def _measure(paths, count, run, compare, modes=None):
    if count <= 0 or count % 2:
        raise ValueError("--pairs must be positive and even")
    binaries = [path.resolve(strict=True) for path in paths]
    inputs = [identity(path) for path in binaries]
    if modes is None and inputs[0]["sha256"] == inputs[1]["sha256"]:
        raise ValueError("expected distinct binaries")

    def launch(index):
        return run(binaries[index]) if modes is None else run(binaries[0], modes[index])

    # Validate warmups against the workload too, but exclude their timings.
    warmup = [launch(0), launch(1)]
    pairs = []
    for i in range(count):
        pair = [None, None]
        for index in (i % 2, 1 - i % 2):
            pair[index] = launch(index)
        pairs.append(pair)
        if not i:
            compare([warmup, pair])
    if inputs != [identity(path) for path in binaries]:
        raise ValueError("an input changed during the benchmark")
    return dict(inputs=inputs, launch_order="AB,BA", pairs=pairs, summary=compare(pairs))
