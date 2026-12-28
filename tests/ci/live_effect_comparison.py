"""Compare fresh H2 runs. Keep each target's 50 saves separate."""
from hashlib import sha256
import json

from live_effect_report import audit, save_sample
from live_effect_syntax import check_rollback, measured_program

SLOTS = {'dx12': {'dx_vs', 'dx_ps'}, 'vulkan': {'vk_vs', 'vk_ps'}, 'metal': {'msl_vs', 'msl_ps'}}
SLOTS['dual'] = SLOTS['dx12'] | SLOTS['vulkan']


def timing(data, target, steps, prior, recovered):
    samples = data['samples']
    if data['requested_target'] != target or len(samples) != 50:
        raise ValueError('Expected 50 saves for this target')
    history = []
    for revision, row in enumerate(samples, 6):
        if any(type(row[key]) is not int for key in ('revision', 'a', 'b', 'us')):
            raise ValueError('Expected integer save fields')
        if row['package_sha256'] != measured_program(revision, prior, recovered)['package_sha256']:
            raise ValueError(f'Wrong H2 timing program at r{revision}')
        values = row['revision'], row['a'], row['b']
        history.append(save_sample(steps, history, values, revision, row['us']))
    times = sorted(row['us'] for row in history)
    if (data['p50_us'], data['p95_us']) != (times[24], times[47]):
        raise ValueError('Inconsistent H2 percentiles')
    return dict(count=len(history), p50_us=times[24], p95_us=times[47])


class Comparison:
    def __init__(self):
        self.device = None
        self.inputs = None
        self.packages = {}
        self.stages = {}
        self.preserved = {}

    def program(self, package, target, revision):
        if (package['target'] != target or package['revision'] != revision
                or package['version'] != (1 if target == 'dual' else 2)
                or set(package['stages']) != SLOTS[target]):
            raise ValueError('H2 package does not match the renderer request or final publication')
        inputs = package['compiler'], package['wrapper_sha256'], package['dependencies']
        if self.inputs is not None and inputs != self.inputs:
            raise ValueError('Changed compiler, wrapper or sources across H2 comparisons')
        self.inputs = inputs
        fingerprint = package['package_sha256'], package['receipt_sha256']
        if self.packages.setdefault(target, fingerprint) != fingerprint:
            raise ValueError('Same target produced different final package or receipt')
        for slot, digest in package['stages'].items():
            if self.stages.setdefault(slot, digest) != digest:
                raise ValueError(f'Different stage for {slot} between H2 packages')

    def record(self, directory, system, backend, target, mode, package):
        files = {}

        def read(name):
            raw = (directory / name).read_bytes()
            files[name] = sha256(raw).hexdigest()
            return json.loads(raw)

        report = read('report.json')
        measure = mode == 'measure'
        revision = 55 if measure else 5
        steps = report['steps']
        device = audit(steps, system, measure)
        if (device['software'] or any(report[key] != value for key, value in device.items())
                or report['requested_target'] != target or report['backend'] != backend
                or report['revision'] != revision or report['level'] != 'T2' or report['input'] != 'TestContext'
                or report['status'] != 'intentional-mismatch' or report['mismatches'] != 64):
            raise ValueError('Expected a hardware T2 readback with the correct H2 mode and revision')
        identity = device['adapter'], report['scale'], report['framebuffer']
        if self.device is not None and self.device != identity:
            raise ValueError('Changed H2 adapter, scale or framebuffer')
        self.device = identity
        self.program(package, target, revision)
        result = dict(case=directory.name, backend=backend, mode=mode, package=package, files=files)
        if mode == 'reject':
            rejected = read('rejection.json')
            other = 'dx12' if backend == 'vulkan' else 'vulkan'
            if (rejected['revision'] != 4 or rejected['version'] != 2 or rejected['target'] != other
                    or set(rejected['stages']) != SLOTS[other] or rejected['compiler'] != package['compiler']
                    or rejected['dependencies'] != self.preserved[target]['dependencies']
                    or rejected['dependencies']['progress.slang'] != package['dependencies']['progress.slang']
                    or rejected['dependencies']['color.slang'] == package['dependencies']['color.slang']):
                raise ValueError('Expected the incompatible r4 producer, followed by the repaired r5')
            result['rejected'] = rejected
        else:
            syntax = read('syntax.json')
            check_rollback(syntax, package)
            prior = syntax['preserved']
            if set(prior['stages']) != SLOTS[target] or self.preserved.setdefault(target, prior) != prior:
                raise ValueError('Inconsistent r3 program across H2 runs')
            result['syntax'] = syntax
            if measure:
                result['timing'] = timing(read('timings.json'), target, steps, prior, package)
        return result
