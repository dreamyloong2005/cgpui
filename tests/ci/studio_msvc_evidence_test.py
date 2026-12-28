"""Check real evidence parsing without invoking mcpp, link.exe or any native windows."""
from hashlib import sha256
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_msvc_evidence as evidence
from size_tools.studio_links import Link
from size_tools.studio_msvc_source import write

CPP = 'obj/cgpui_ui/12345678/__ws/src/ui/widget.obj'
C = 'obj/vendor_plutovg/abcd3321/source/path.obj'
OUTPUTS = {'lab_studio': 'example-studio'}
BIN = 'bin/example-studio/lab_studio.exe'
LOG = (f'# ninja log v7\n0\t12\t10\t{CPP}\tf0\n12\t19\t20\t{C}\tf1\n'
       f'19\t54\t40\t{BIN}\tf2\n').encode()


def edges(a=CPP, b=C, libs=('a.lib', 'b.lib', 'a.lib')):
    return {'lab_studio': Link([a, b], list(libs), {})}


class EvidenceTests(unittest.TestCase):
    def test_only_package_instance_hashes_are_ignored(self):
        order = evidence.ordered_links(edges())
        self.assertEqual(order, evidence.ordered_links(edges(CPP.replace('12345678', '22222222'))))
        for changed in (edges(C, CPP), edges(CPP.replace('cgpui_ui', 'cgpui_app')),
                        edges(libs=['a.lib', 'b.lib']), edges(libs=['b.lib', 'a.lib', 'a.lib'])):
            self.assertNotEqual(order, evidence.ordered_links(changed))

    def test_fresh_link_timing_covers_each_action_once(self):
        for version in (b'v6', b'v7'):
            log = LOG.replace(b'v7', version)
            result = evidence.timings(log, edges(), OUTPUTS)
            self.assertEqual(result['link_action_ms'], {'lab_studio': 35})
            self.assertEqual(result['ninja_log_sha256'], sha256(log).hexdigest())
            self.assertEqual(result['ninja_log_version'], version.decode())
        for raw in (LOG.replace(b'v7', b'v5'), LOG.replace(b'v7', b'v8'), LOG.replace(C.encode(), b'unrelated.obj'),
                    LOG.replace(b'19\t54', b'18\t54'), LOG.replace(b'19\t54', b'19\t19'),
                    LOG.replace(BIN.encode(), b'other.exe'), LOG + LOG.splitlines(True)[1],
                    LOG.replace(b'12\t19', b'0\t8'), LOG.replace(b'\tf0', b'\tbad command'),
                    LOG.replace(b'\t40\t', b'\t-1\t'), LOG + LOG.splitlines(True)[-1]):
            for version in (b'v6', b'v7'):
                with self.subTest(raw=raw, version=version), self.assertRaises(ValueError):
                    evidence.timings(raw.replace(b'v7', version), edges(), OUTPUTS)

    def fixture(self, configure, *, legacy=False):
        folder = Path(self.enterContext(TemporaryDirectory())).resolve()
        linker = folder / 'link.exe'
        for tool in ('cl.exe', 'link.exe', 'dumpbin.exe'):
            write(folder / tool, tool.encode())
        source = folder / 'source'
        target = source / 'target/x86_64-windows-msvc/1234567890abcdef'
        write(target / 'build.ninja', b'graph')
        database = []
        for obj, filename in [(CPP, 'src/ui/widget.cpp'), (C, 'third_party/plutovg/source/path.c')]:
            file = source / filename
            write(file, b'source')
            args = [str(folder / 'cl.exe'), '/O2', '/MT', '/DNDEBUG', '-c', str(file), '-o', str(target / obj)]
            database.append(dict(arguments=args, directory=str(target), file=args[-3], output=args[-1]))
            if not configure:
                write(target / obj, b'object')
        db = folder / 'release/commands.json'
        write(db, json.dumps(database).encode())
        receipt = dict(cache='local', jobs=1, profile='release', source_sha256='source',
                       directory=target.name, configure_only=configure,
                       commands_sha256=evidence.digest(db), graph_sha256=evidence.digest(target / 'build.ninja'))
        if not configure:
            write(target / BIN, b'image')
            write(target / '.ninja_log', LOG)
            if not legacy:
                receipt['ninja_log_sha256'] = sha256(LOG).hexdigest()
            receipt.update(programs={'lab_studio': evidence.digest(target / BIN)})
        write(folder / 'release/receipt.json', json.dumps(receipt).encode())
        self.enterContext(patch.object(evidence, 'check'))
        self.enterContext(patch.object(evidence, 'targets', return_value=([], OUTPUTS)))
        self.enterContext(patch.object(evidence, 'configured_edges' if configure else 'probe_edges',
                                       return_value=edges()))
        self.kinds = self.enterContext(patch.object(evidence, 'object_kinds', return_value={'coff': 2}))
        self.run_check = lambda: evidence.inspect(folder, 'source', 'release', receipt, linker, configure=configure)
        return target, db

    def test_configure_without_objects_never_reports_a_link(self):
        target, db = self.fixture(True)
        result = self.run_check()
        self.assertEqual(result['languages'], {'.cpp': 1, '.c': 1})
        self.assertEqual(result['unique_objects'], 2)
        self.assertNotIn('objects_sha256', result)
        self.assertNotIn('link_action_ms', result)
        self.kinds.assert_not_called()
        for file in (target / 'build.ninja', db, db.with_name('receipt.json')):
            old = file.read_bytes()
            file.write_bytes(b'{}')
            with self.subTest(file=file), self.assertRaisesRegex(ValueError, 'Changed MSVC'):
                self.run_check()
            file.write_bytes(old)

    def test_real_mode_needs_objects_build_log_and_unchanged_artifact(self):
        target, _ = self.fixture(False)
        result = self.run_check()
        self.assertEqual(result['object_bytes'], 12)
        self.assertEqual(result['object_kinds'], {'coff': 2})
        self.assertEqual(result['link_action_ms']['lab_studio'], 35)
        self.kinds.assert_called_once()
        for file in (target / CPP, target / '.ninja_log', target / BIN):
            data = file.read_bytes()
            file.write_bytes(b'')
            with self.subTest(file=file), self.assertRaises(ValueError):
                self.run_check()
            file.write_bytes(data)

    def test_valid_but_changed_log_must_not_supply_link_times(self):
        target, _ = self.fixture(False)
        (target / '.ninja_log').write_bytes(LOG.replace(b'54', b'53'))
        with self.assertRaisesRegex(ValueError, 'Ninja log'):
            self.run_check()

    def test_legacy_build_still_checks_actions_but_cannot_claim_link_times(self):
        target, _ = self.fixture(False, legacy=True)
        self.assertNotIn('link_action_ms', self.run_check())
        (target / '.ninja_log').write_bytes(LOG.replace(b'19\t54', b'0\t54'))
        with self.assertRaises(ValueError):
            self.run_check()


if __name__ == '__main__':
    unittest.main()
