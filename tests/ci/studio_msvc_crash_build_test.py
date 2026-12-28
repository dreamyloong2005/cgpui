"""Offline two-object crash-probe build evidence. No compiler, linker or probe is run."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from studio_msvc_codeview_test import C13, SYMBOLS, TYPES, coff, lines
from size_tools import studio_msvc_crash_build as probe
from size_tools.studio_msvc_files import digest, write


class CrashBuildTests(unittest.TestCase):
    def setUp(self):
        base = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.source = base / 'source'
        self.linker = base / 'tools/link.exe'
        self.index = 0
        self.enterContext(patch.dict(probe.os.environ, {k: '' for k in ('CL', '_CL_', 'LINK', '_LINK_')}))
        for name in ('cl.exe', 'link.exe', 'dumpbin.exe'):
            write(self.linker.with_name(name), name.encode())
        for name in ('build.ps1', 'mcpp-env.ps1'):
            write(self.source / 'scripts/dev' / name, b'wrapper')
        (self.source / 'include').mkdir()
        self.mock = self.enterContext(patch.object(probe.subprocess, 'run', side_effect=self.compile))
        self.change = lambda rows, graph, log, data: None
        self.raw = coff(TYPES, SYMBOLS, (b'.debug$S', C13 + lines()))

    def trial(self):
        self.index += 1
        self.root = self.source.parent / f'probe{self.index}'
        return probe.build(self.root, self.source, self.linker)

    def compile(self, args, *, cwd, env, **kwargs):
        self.assertEqual(cwd, self.root)
        self.assertEqual(args[:5], ['pwsh', '-NoProfile', '-File', 'scripts/dev/build.ps1', '--profile'])
        self.assertEqual((args[5], args[args.index('-j') + 1], env['MCPP_JOBS']), ('ship-lines', '1', '1'))
        self.assertTrue(kwargs['check'])
        target = self.target = cwd / 'target/x86_64-windows-msvc/0123456789abcdef'
        archive = target / 'bin/probe/probe_objects.lib'
        write(archive, b'!<arch>\nfixture')
        cfg = dict(profile='ship-lines', triple='x86_64-pc-windows-msvc', outputDir=str(target))
        data = dict(configuration=cfg, status='ok',
                    artifacts=[dict(kind='static', name='probe_objects', path=str(archive))])
        cl = self.linker.with_name('cl.exe')
        flags = ['/std:c++latest', '/Z7', '/nologo', '/EHsc', '/utf-8', '/MT',
                 '/ifcSearchDir', str(target / 'ifc.cache'), '/O2', '/DNDEBUG']
        unit = ['/Zc:__cplusplus', '-D__MCPP_TARGET_WINDOWS__=1']
        graph = [f'{name} = "{tool.as_posix()}"' for name, tool in [('cc', cl), ('cxx', cl), ('ld', self.linker)]]
        graph.append('cxxflags = ' + ' '.join(flags[:7] + [f'"{flags[7]}"'] + flags[8:]))
        log = ['# ninja log v6']
        items, rows = [], []
        for i, stem in enumerate(('studio_crash_probe', 'studio_crash_unwind')):
            name = f'obj/trial_probe/abcde123/{stem}.obj'
            items.append(name)
            file = cwd / 'probe' / (stem + '.cpp')
            obj = target / name
            write(obj, self.raw)
            include = self.source / 'include'
            params = [str(cl), '-I' + str(include), *flags, *unit, '-c', str(file), '-o', str(obj)]
            rows.append(dict(arguments=params, file=str(file), output=str(obj), directory=str(target)))
            graph.extend([f'build {name} : cxx_object {file.as_posix()} | dependency.dd',
                          '  dyndep = dependency.dd', f'  local_includes = "/I{include.as_posix()}"',
                          '  unit_cxxflags = ' + ' '.join(unit)])
            log.append(f'{i}\t{i+1}\t0\t{name}\tabc')
        graph.append('build bin/probe/probe_objects.lib : cxx_archive ' + ' '.join(items))
        log.append('2\t4\t0\tbin/probe/probe_objects.lib\tdef')
        self.change(rows, graph, log, data)
        write(Path(env['MCPP_COMPILE_COMMANDS']), json.dumps(rows).encode())
        write(target / 'build.ninja', '\n'.join(graph).encode())
        write(target / '.ninja_log', '\n'.join(log).encode())
        event = dict(kind='mcpp.build', mcpp=dict(version='2026.12.13.2'), data=data)
        return SimpleNamespace(stdout=json.dumps(event).encode())

    def test_two_verified_codeview_objects_without_exe(self):
        objects, report = self.trial()
        self.assertEqual([p.stem for p in objects], ['studio_crash_probe', 'studio_crash_unwind'])
        self.assertEqual(report['codeview']['objects_with_lines'], 2)
        self.assertEqual(report['tools_sha256']['cl.exe'], digest(self.linker.with_name('cl.exe')))
        for obj in objects:
            self.assertEqual(report['objects'][obj.relative_to(self.target).as_posix()]['sha256'], digest(obj))
        with self.assertRaises(FileExistsError):
            probe.build(self.root, self.source, self.linker)
        self.mock.assert_called_once()

    def test_reject_compile_drift_and_incomplete_history(self):
        for change in (
                lambda r, g, l, d: r[0]['arguments'].remove('/Z7'),
                lambda r, g, l, d: r[1]['arguments'].insert(1, '/Zi'),
                lambda r, g, l, d: r.append(r[0]),
                lambda r, g, l, d: r[1].update(output=r[0]['output']),
                lambda r, g, l, d: g.__setitem__(3, g[3].replace('/MT', '/MD')),
                lambda r, g, l, d: g.append(g[-1]),
                lambda r, g, l, d: l.pop(1),
                lambda r, g, l, d: l.append(l[-1]),
                lambda r, g, l, d: d['artifacts'][0].update(kind='bin'),
                lambda r, g, l, d: (self.root / 'probe/studio_crash_unwind.hpp').write_bytes(b'changed')):
            self.change = change
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.trial()

    def test_reject_missing_codeview_lines_and_overrides(self):
        with patch.dict(probe.os.environ, CL='/Zi'), self.assertRaises(ValueError):
            self.trial()
        self.mock.assert_not_called()
        self.raw = coff(TYPES, SYMBOLS)
        with self.assertRaisesRegex(ValueError, 'line'):
            self.trial()


if __name__ == '__main__':
    unittest.main()
