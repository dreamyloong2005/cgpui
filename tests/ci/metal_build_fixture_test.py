"""Exercise the combined Metal package, executable and explicit-input gate without a native build."""
from contextlib import redirect_stderr
from io import StringIO
import json
from pathlib import Path
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from media_darwin_edges_test import RULE, TOOLS
from media_macos_release_test import OBJECT
import metal_consumers_fixture_test as consumers
from metal_payloads_fixture_test import macho
from metal_release_fixture_test import ENTRIES, EXTERNAL, NATIVE, ROOT, objects
import metal_release as gate


class MetalBuild(unittest.TestCase):
    def setUp(self):
        controls = consumers.MetalConsumers()
        self.addCleanup(controls.doCleanups)
        controls.setUp()
        self.enterContext(redirect_stderr(StringIO()))
        self.work = controls.root.resolve()
        paths = controls.args
        self.args = SimpleNamespace(jobs=1, mesh=list(map(Path, paths[1:3])),
                                    compute=list(map(Path, paths[4:7])), graph=list(map(Path, paths[8:10])))
        self.external = controls.bin / EXTERNAL
        self.external.parent.mkdir()
        self.external.write_bytes(macho() + b'blit')
        self.inline = controls.inline
        self.graph = TOOLS + RULE
        records = {}
        artifacts = []
        for name in ENTRIES:
            program = self.work / 'bin' / name
            artifacts.append(dict(kind='bin', path=str(program), name=program.name))
            rows = objects(name)
            self.graph += f'build bin/{name} : cxx_link {" ".join(rows)}\n'
            records.update(rows)
        self.db = []
        for obj, row in records.items():
            src = str(ROOT / row['source'])
            path = self.work / obj
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(OBJECT)
            self.db.append(dict(directory=str(self.work), file=src, output=obj,
                                arguments=['clang++', '-c', src, '-o', obj]))
        outputs = [*records, *('bin/' + key for key in ENTRIES)]
        log = '# ninja log v7\n' + ''.join(f'1\t2\t3\t{obj}\tabcd\n' for obj in outputs)
        (self.work / '.ninja_log').write_text(log, encoding='utf8')
        self.data = dict(status='ok', artifacts=artifacts, configuration=dict(
            triple='aarch64-apple-macosx26.0', fingerprint='test', profile='release', outputDir=str(self.work)))

    def build(self, entries, jobs, inspect):
        self.assertEqual((entries, jobs), (ENTRIES, 1))
        (self.work / 'build.ninja').write_text(self.graph, encoding='utf8')
        return inspect('fixture', self.data, json.dumps(self.db).encode(), self.work)

    def test_eight_programs_and_seven_packages(self):
        with patch.object(gate.darwin_build, 'release', side_effect=self.build) as build:
            report = gate.release(self.args)
        build.assert_called_once()
        self.assertEqual(len(report['external']), 7)
        self.assertEqual(report['programs'].keys(), ENTRIES.keys())
        for name, row in report['programs'].items():
            counts = row['offscreen_objects']
            self.assertEqual(counts['native-metal'], int(name == NATIVE))
            self.assertEqual(counts['external-metal'], int(name == EXTERNAL))
            self.assertEqual(row['link_inputs'], len(objects(name)))

    def test_missing_link_even_with_expected_msl_and_compiled_object(self):
        self.graph = self.graph.replace(' : cxx_link ', ' : phony ', 1)
        with patch.object(gate.darwin_build, 'release', side_effect=self.build), self.assertRaises(ValueError):
            gate.release(self.args)

    def test_embedded_callback_in_external_probe_even_with_valid_inputs(self):
        self.external.write_bytes(self.external.read_bytes() + self.inline)
        with patch.object(gate.darwin_build, 'release', side_effect=self.build), self.assertRaises(ValueError):
            gate.release(self.args)

    def test_reject_package_drift_and_duplicate_before_build(self):
        def drift(*args):
            self.args.mesh[0].write_bytes(b'changed')
            return {}
        with patch.object(gate.darwin_build, 'release', side_effect=drift), self.assertRaises(ValueError):
            gate.release(self.args)
        self.args.mesh[0] = self.args.mesh[1]
        with patch.object(gate.darwin_build, 'release') as build, self.assertRaises(ValueError):
            gate.release(self.args)
        build.assert_not_called()


if __name__ == '__main__':
    unittest.main()
