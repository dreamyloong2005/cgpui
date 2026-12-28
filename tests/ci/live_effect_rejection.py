"""Drive one valid, deliberately incompatible r4 through the regular live feed."""
import json

from live_effect_edits import FIXED, RED, check_edit, theme
from live_effect_package import package_evidence
from watch_effect import EffectWatch, inputs


class TargetRejection:
    def __init__(self, backend, target, measure):
        if measure or target != backend:
            raise ValueError('Target rejection requires a traced single-target probe')
        self.backend = backend
        self.other = 'dx12' if backend == 'vulkan' else 'vulkan'
        self.prior = self.evidence = self.recovered = None

    def confirm(self, line, steps, folder):
        if (line != 'rejection revision=4 active=3 reason=missing-target'
                or len(steps) != 4 or self.evidence is not None):
            raise ValueError('Invalid or misplaced prebuild rejection')
        candidate = package_evidence(folder, self.other, expected_config=theme(8))
        if (candidate['revision'] != 4 or not self.prior or candidate['compiler'] != self.prior['compiler']
                or candidate['dependencies'] != self.prior['dependencies']):
            raise ValueError('Missing successful r4 publication')
        self.evidence = candidate

    def advance(self, watch, folder, step):
        if step < 3:
            return watch
        if watch.revision != step or not watch.ready or step not in (3, 4, 5) or watch.failed_compile_exit is not None:
            raise ValueError('Missing prebuild checkpoint')
        check_edit(watch.pending, inputs(watch.source, watch.live), step, FIXED if step == 5 else RED, self.prior)
        target = self.other if step == 4 else self.backend
        package = package_evidence(folder, target, expected_config=theme(8 if step == 4 else 20))
        if package['revision'] != step or (step == 4 and package != self.evidence):
            raise ValueError('Stale prebuild publication')
        if step == 5:
            self.recovered = package
            return watch
        if step == 3:
            self.prior = package
        # Restart only the offline producer. Neither the native consumer nor
        # its windows are restarted. A fresh cache forces each target to build.
        target = self.other if step == 3 else self.backend
        next_watch = EffectWatch(watch.source, watch.live, folder, target=target)
        next_watch.revision = watch.revision
        return next_watch

    def finish(self, report):
        if not self.evidence or not self.recovered:
            raise ValueError('Unconfirmed prebuild rejection')
        with (report / 'rejection.json').open('x', encoding='utf8') as out:
            json.dump(self.evidence, out, indent=2)
