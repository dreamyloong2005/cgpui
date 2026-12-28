"""Run only our generated Studio programs, with no build SDK on the loader path."""
import os
import re
import subprocess

from .studio_elf_bundle import resources
from .studio_elf_compile import digest
from .studio_elf_inputs import DRIVER, PROGRAM
from .studio_archive import unpack
from .studio_elf_stack import unwind


def environment(system, home):
    if system not in ('x11', 'wayland'):
        raise ValueError('Expected X11 or Wayland')
    keys = ('DISPLAY', 'XAUTHORITY', 'WAYLAND_DISPLAY', 'XDG_RUNTIME_DIR', 'VK_DRIVER_FILES')
    return dict({k: os.environ[k] for k in keys if k in os.environ}, HOME=str(home),
                PATH='/usr/bin:/bin', LC_ALL='C', DEBUGINFOD_URLS='',
                CGPUI_RENDERER='vulkan', CGPUI_LINUX_BACKEND=system)


def dependencies(text, tags):
    entries = {}
    for line in text.splitlines():
        if re.fullmatch(r'\s*linux-vdso\.so\.1 \(0x[\da-f]+\)', line):
            continue
        if re.fullmatch(r'\s*/lib64/ld-linux-x86-64\.so\.2 \(0x[\da-f]+\)', line):
            if 'ld-linux-x86-64.so.2' in entries:
                raise ValueError('Duplicate loader path')
            entries['ld-linux-x86-64.so.2'] = '/lib64/ld-linux-x86-64.so.2'
            continue
        match = re.fullmatch(r'\s*(\S+) => (/(?:usr/)?lib(?:64)?/(?:x86_64-linux-gnu/)?([^/ ]+)) \(0x[\da-f]+\)', line)
        if not match or match[1] != match[3] or match[1] in entries:
            raise ValueError('Unexpected loader resolution; expected system libraries only')
        entries[match[1]] = match[2]
    needed = {name for key, name in tags if key == 'NEEDED'}
    if not needed or not needed <= entries.keys():
        raise ValueError('Missing initial ELF dependencies')
    return entries


def media_skipped(text):
    """Linux size trials exclude media even when the host has a working audio server."""
    return (text.count('media=') == 1
            and re.search(r'(?<!\S)media=skipped reason=audio-not-authorized(?!\S)', text) is not None)


def probe(text, system):
    devices = re.findall(r'^(.+) software=([01]) system=(\w+) scale=(\S+) first_data_ms=', text, re.M)
    expected = (f'studio requested_backend=vulkan requested_system={system}',
                'pages=300 markdown_blocks=10000',
                'marker_pixels=25 ocean_pixels=25 page_pixels=25', 'shared_slots=1', 'idle_uploads=0',
                'studio input=injected physical=unverified grid=ok chart=ok float=ok restore=ok '
                'dates=ok markdown=ok pdf=ok map=ok 3d=ok budget=ok')
    if (len(devices) != 1 or devices[0][2] != system or not 0 < float(devices[0][3]) <= 16
            or 'studio failed' in text or not media_skipped(text)
            or any(len(re.findall(r'(?<!\S)' + re.escape(token) + r'(?!\S)', text)) != 1 for token in expected)):
        raise ValueError('Incomplete Linux Studio scenario')
    adapter, software, _, scale = devices[0]
    return dict(adapter=adapter, software=software == '1', scale=float(scale))


def launch(exe, expected, args, env, log):
    if exe.resolve(strict=True) != exe or digest(exe) != expected:
        raise ValueError('Changed Studio program before launch')
    with log.open('xb') as out, log.with_suffix('.err').open('xb') as err:
        status = subprocess.run([exe, *args], cwd=exe.parent, env=env, timeout=90, stdout=out, stderr=err)
    if status.returncode or log.with_suffix('.err').stat().st_size or digest(exe) != expected:
        raise ValueError(f'Studio failed or changed: {log}')
    return log.read_text('utf8')


def exercise(output, stage, systems, source, pdfium, document):
    if not systems:
        raise ValueError('Expected at least one window system')
    programs = {}
    for name, row in stage['variants'].items():
        root = output / name
        if 'bundle' in row:
            folder = root / 'unpacked'
            folder.mkdir()
            exe = folder / PROGRAM
            runtime = row['bundle']['runtime']
            unpack(root / 'runtime.zip', runtime, exe)
            exe.chmod(0o755)
            programs[name] = exe, runtime['sha256']
        else:
            programs[name] = root / PROGRAM, row['sha256']
    evidence = dict(cases={})
    inputs = dict(CGPUI_PDFIUM=str(pdfium), CGPUI_PDF_FIXTURE=str(document))
    for system in systems:
        logs = output / system
        home = logs / 'home'
        logs.mkdir()
        home.mkdir()
        env = environment(system, home)
        smoke = dict(env, CGPUI_EXIT_AFTER_FIRST_FRAME='1')
        for name, (exe, expected) in programs.items():
            if exe.resolve(strict=True) != exe or digest(exe) != expected:
                raise ValueError('Changed Studio program before loader inspection')
            resolved = subprocess.check_output(['/lib64/ld-linux-x86-64.so.2', '--list', exe],
                                               cwd=exe.parent, env=env, timeout=30, text=True)
            libraries = dependencies(resolved, stage['variants'][name]['dynamic'])
            if evidence.setdefault('initial_libraries', libraries) != libraries:
                raise ValueError('Changed system dependencies')
            for mode, settings in (('bare', smoke), ('external', smoke | inputs)):
                launch(exe, expected, [], settings, logs / f'{name}-{mode}.txt')
            if 'bundle' in stage['variants'][name] and list(exe.parent.iterdir()) != [exe]:
                raise ValueError('Expected a standalone unpacked program')
        text = launch(output / DRIVER, stage['driver_sha256'], ['vulkan', '--system', system],
                      env | inputs, logs / 'probe.txt')
        evidence['cases'][system] = dict(device=probe(text, system), first_frames=2 * len(programs),
                                         injected_scenario=True, probe_output=text.splitlines())
    if stage['matched'] == 'gc':
        bundle = stage['variants']['gc']['bundle']
        if resources(pdfium, document) != bundle['resources']:
            raise ValueError('Changed external PDF inputs')
        evidence['stack'] = unwind(programs['gc'][0], output / 'gc', bundle, smoke, source)
        evidence['stack_system'] = system
    return evidence
