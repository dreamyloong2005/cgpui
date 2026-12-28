"""CPU-only reproduction of the native queue evidence and growth checks."""
from contextlib import redirect_stderr, redirect_stdout
import io
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from external_pressure_samples_fixture_test import fixture
from scripts.dev import check_dx12_queue_pressure as audit


def experiment(directory):
    session = dict(session='locked', ac_line=1, remote=False)
    order = ['queue', 'reuse', 'reuse', 'queue'] * 3
    inputs = dict(backend='dx12', surface='win32', allow_software=False, session=session, order=order)
    (directory / 'inputs.json').write_text(json.dumps(inputs))
    runs = []
    for i, mode in enumerate(order, 1):
        stem = f'{i:02}-{mode}'
        log = fixture(mode=mode)
        if i == 12:  # An intermediate spike in just one process must count.
            log = log.replace('handles=5', 'handles=7', 2).replace('handles=7', 'handles=5', 1)
            log = log.replace('local_usage_bytes=0', 'local_usage_bytes=8', 2)
            log = log.replace('local_usage_bytes=8', 'local_usage_bytes=0', 1)
        raw = directory / (stem + '.log')
        raw.write_text(log)
        status = dict(exit=0, session=session, raw=audit.identity(raw))
        (directory / (stem + '.json')).write_text(json.dumps(status))
        runs.append(audit.parse(log, 'dx12', 'win32', mode))
    summary = audit.summarize(runs)
    (directory / 'report.json').write_text(json.dumps(dict(inputs=inputs, summary=summary)))
    return summary


class QueueBudget(unittest.TestCase):
    def test_intermediate_peak_and_unavailable_memory(self):
        with TemporaryDirectory() as tmp, redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO()):
            summary = experiment(Path(tmp))
            def check(mode, handles, local):
                return audit.main([tmp, mode, '--max-handles', str(handles), '--max-local-bytes', str(local)])
            self.assertEqual(check('reuse', 0, 0), 0)
            self.assertEqual(check('queue', 2, 8), 0)
            self.assertEqual(check('queue', 1, 8), 1)
            self.assertEqual(check('queue', 2, 7), 1)
            summary['processes'][0]['memory']['drained']['local_usage_bytes']['available'] -= 1
            with self.assertRaises(ValueError):
                audit.growth(summary, 'queue')

    def test_replay_requires_complete_unchanged_evidence(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            experiment(root)
            for name, old, new in (('01-queue.json', '"exit": 0', '"exit": 7'),
                                   ('02-reuse.json', 'locked', 'unlocked'),
                                   ('04-queue.log', 'adapter=Example', 'adapter=Other'),
                                   ('inputs.json', 'locked', 'unknown'),
                                   ('inputs.json', '"queue", "reuse", "reuse", "queue", ', ''),
                                   ('report.json', '"pairs": 6', '"pairs": 8')):
                path = root / name
                saved = path.read_bytes()
                self.assertIn(old.encode(), saved)
                path.write_bytes(saved.replace(old.encode(), new.encode(), 1))
                with self.subTest(file=name), self.assertRaises(ValueError):
                    audit.replay(root)
                path.write_bytes(saved)
            (root / 'report.json').unlink()
            with self.assertRaises(OSError):
                audit.replay(root)


if __name__ == '__main__':
    unittest.main()
