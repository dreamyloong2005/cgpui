"""Measure section recycling and stripping independently, preserving the mcpp originals."""
import os
import shutil
import subprocess
import sys

from . import studio_elf_map
from .studio_elf_bundle import inventory
from .studio_elf_compile import check_environment, digest
from .studio_elf_inputs import DRIVER, PROGRAM, object_hash, verified
from .studio_elf_profiles import CANDIDATES
from .svg_elf_link import dynamic
from .svg_elf_size import footprint
from .svg_elf_symbols import build_id, sections, split, tool

GC = '-Wl,--gc-sections'
# Start with a new child-resource counter for each diagnostic link. Linux reports the
# largest child peak (including waited descendants), NOT a sum of concurrent RSS.
MEASURE = """
import resource, subprocess, sys, time
start = time.perf_counter_ns()
subprocess.run(['/usr/bin/g++', *sys.argv[1:]], check=True, timeout=600, stdout=sys.stderr)
print(time.perf_counter_ns() - start, resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss)
"""


def describe(exe):
    raw = exe.read_bytes()
    return dict(bytes=len(raw), sha256=digest(exe), build_id=build_id(sections(raw)),
                dynamic=dynamic(tool('readelf', '-Wd', exe).decode('utf8')), **footprint(raw, PROGRAM))


def link(root, directory, objects, flags, gc):
    root.mkdir()
    target, link_map = root / PROGRAM, root / 'studio.map'
    args = [arg for arg in flags if arg != GC]
    if gc:
        if GC in flags:
            args = flags
        else:
            args.append(GC)
    stats = subprocess.check_output([sys.executable, '-I', '-c', MEASURE, *objects, '-o', target, *args,
                                     '-Xlinker', '-Map', '-Xlinker', link_map],
                                    cwd=directory, env=dict(os.environ, LC_ALL='C'), timeout=610)
    elapsed, peak = map(int, stats.split())
    if min(elapsed, peak) <= 0:
        raise ValueError('Missing diagnostic link cost')
    return dict(describe(target), link_ns=elapsed, largest_child_peak_kib=peak, gc=gc)


def package(root, pdfium, document):
    runtime, symbols = root / 'runtime', root / 'symbols'
    runtime.mkdir()
    symbols.mkdir()
    program = runtime / PROGRAM
    shutil.copyfile(root / PROGRAM, program)
    program.chmod(0o755)
    lines = split(program, symbols)
    (symbols / lines['debug_file']).chmod(0o644)
    if dynamic(tool('readelf', '-Wd', program).decode()) != dynamic(tool('readelf', '-Wd', root / PROGRAM).decode()):
        raise ValueError('Dynamic tags changed after symbol separation')
    bundle = inventory(runtime, symbols, pdfium, document)
    if lines['exe_sha256'] != bundle['runtime']['sha256'] or lines['debug_sha256'] != bundle['symbols']['sha256']:
        raise ValueError('Studio program or symbols changed during packaging')
    return dict(bundle, main_line=lines['line'], main_source=lines['source'], main_address=lines['main_address'])


def stage(folder, output, profile, pdfium, document, *, matched_only=False):
    check_environment()
    receipt, files, directory, objects, flags = verified(folder, profile)
    ship = profile in CANDIDATES
    if flags.count(GC) != int(ship):
        raise ValueError('Unexpected recycling setting')
    output.mkdir()
    original = describe(files[PROGRAM])
    matched = 'gc' if ship else 'direct'
    variants = {}
    for variant in ((matched,) if matched_only else ('direct', 'gc')):
        root = output / variant
        row = link(root, directory, objects, flags, variant == 'gc')
        if variant == matched and (root / PROGRAM).read_bytes() != files[PROGRAM].read_bytes():
            raise ValueError('Studio map replay differs from the mcpp application')
        if row['dynamic'] != original['dynamic']:
            raise ValueError('ELF dependencies or search paths changed')
        if ship:
            row['bundle'] = package(root, pdfium, document)
        variants[variant] = row
    if matched_only:
        maps, _, libraries = studio_elf_map.read(output / matched / 'studio.map', original['file_sections']['.text'])
        maps['lto_text_bytes'] = libraries['<gcc-lto>']
        if bool(maps['lto_text_bytes']) != bool(receipt['lto_objects']):
            raise ValueError('GCC plugin inputs and retained .text partitions disagree')
    else:
        maps = studio_elf_map.compare(*(output / mode / 'studio.map' for mode in variants),
                                      *(row['file_sections']['.text'] for row in variants.values()))
    if (object_hash(directory, objects) != receipt['app_objects_sha256']
            or any(digest(path) != receipt['programs'][name] for name, path in files.items())):
        raise ValueError('Changed mcpp program during Studio trial')
    # The driven test owns its own main, never distribute it with the actual app.
    driver = output / DRIVER
    shutil.copyfile(files[DRIVER], driver)
    driver.chmod(0o755)
    if ship:
        separate = output / 'probe-symbols'
        separate.mkdir()
        split(driver, separate)
    return dict(build=receipt, matched=matched, variants=variants, maps=maps, driver_sha256=digest(driver))
