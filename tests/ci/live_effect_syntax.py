"""H2 syntax rollback and timed saves against the preserved r3 and recovered r5 programs."""
from hashlib import file_digest
import json
import re

from live_effect_edits import BROKEN, FIXED, RED, check_edit, theme
from live_effect_package import LIVE, package_evidence
from effect_sources import read_bounded
from watch_effect import inputs


def check_diagnostic(row):
    # The probe edits exactly one line; Slang points at its stray semicolon.
    code = row['compiler_exit']
    if (type(code) is not int or not code or row['abnormal_exit'] is not (code < 0 or code >= 0x80000000)
            or type(row['line']) is not int or type(row['column']) is not int
            or row['line'] != 1 or row['column'] != BROKEN.index(';') + 1 or row['revision'] != 4
            or not re.fullmatch(r'color\.slang: (?:error(?: 20002|\[E20002\])?: )?'
                                r'(?:syntax error\.?|unexpected token[^\r\n]*|expected expression\.?)',
                                row['diagnostic'], re.IGNORECASE)):
        raise ValueError('Expected the r4 syntax error in color.slang, not a tool or wrapper failure')


def check_rollback(row, recovered):
    check_diagnostic(row)
    prior = row['preserved']
    if (prior['revision'] != 3 or recovered['revision'] not in (5, 55)
            or any(prior[k] != recovered[k] for k in ('compiler', 'target', 'wrapper_sha256', 'version'))
            or prior['dependencies']['progress.slang'] != recovered['dependencies']['progress.slang']
            or prior['dependencies']['color.slang'] == recovered['dependencies']['color.slang']
            or prior['receipt_sha256'] == recovered['receipt_sha256']):
        raise ValueError('Expected the same compiler and target with a repaired include')


def measured_program(revision, prior, recovered):
    if not prior or not recovered or prior['package_sha256'] == recovered['package_sha256']:
        raise ValueError('Expected distinct red and repaired H2 programs before timing')
    return prior if revision % 2 == 0 else recovered


class SyntaxRejection:
    def __init__(self):
        self.prior = self.evidence = self.recovered = None

    def advance(self, watch, folder, step):
        if step < 3:
            return watch
        if not watch.ready or watch.revision != step or step not in (3, 4, 5):
            raise ValueError('Missing or stale H2 syntax checkpoint')
        color = {3: RED, 4: BROKEN, 5: FIXED}[step]
        check_edit(watch.pending, inputs(watch.source, watch.live), step, color, self.prior)
        if step != 4:
            package = package_evidence(folder, watch.target or 'dual', expected_config=theme(20))
            if package['revision'] != step or watch.failed_compile_exit is not None:
                raise ValueError('Missing successful H2 publication')
            if step == 3:
                self.prior = package
            else:
                if not self.evidence:
                    raise ValueError('Missing r4 syntax failure')
                check_rollback(self.evidence, package)
                self.recovered = package
            return watch

        code = watch.failed_compile_exit
        raw = read_bounded(watch.path, LIVE.size + 4096)
        if not self.prior or not code or len(raw) <= LIVE.size:
            raise ValueError('Expected a failed stage compilation at r4')
        magic, rev, line, column, config, size, note = LIVE.unpack_from(raw)
        if (magic, config, size, note) != (b'CGL1', 0, 0, len(raw) - LIVE.size):
            raise ValueError('Expected only the compiler diagnostic at r4')
        row = dict(revision=rev, line=line, column=column, diagnostic=raw[LIVE.size:].decode('utf8'),
                   compiler_exit=code, abnormal_exit=code < 0 or code >= 0x80000000, preserved=self.prior)
        check_diagnostic(row)
        for suffix, key in [('', 'package_sha256'), ('.json', 'receipt_sha256')]:
            with (folder / ('progress.cgeffect' + suffix)).open('rb') as stream:
                if file_digest(stream, 'sha256').hexdigest() != self.prior[key]:
                    raise ValueError('Rejected r4 replaced the prior package or receipt')
        self.evidence = row
        return watch

    def verify_save(self, watch, folder):
        if not watch.ready or watch.failed_compile_exit is not None or not 6 <= watch.revision <= 55:
            raise ValueError('Missing successful H2 timing publication')
        expected = measured_program(watch.revision, self.prior, self.recovered)
        actual = package_evidence(folder, watch.target or 'dual', expected_config=theme(20))
        if actual != dict(expected, revision=watch.revision):
            raise ValueError(f'Unexpected H2 program or receipt at r{watch.revision}')
        return actual['package_sha256']

    def finish(self, report):
        if not self.recovered:
            raise ValueError('Missing r5 recovery')
        with (report / 'syntax.json').open('x', encoding='utf8') as out:
            json.dump(self.evidence, out, indent=2)
