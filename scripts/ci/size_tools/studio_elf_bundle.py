"""Inventory one local, unsigned Studio candidate. External resources never enter either ZIP."""
import os
from pathlib import Path
import stat

from resource_tools.files import ordinary
from resource_tools.manifest import make_manifest

from .studio_archive import archive
from .svg_elf_symbols import verify_pair

PROGRAM = 'lab_studio'
DEBUG = PROGRAM + '.debug'


def regular(path):
    if not path.is_absolute() or path.resolve(strict=True) != path:
        raise ValueError(f'Expected an absolute non-linked path: {path}')
    info = ordinary(path)
    if not stat.S_ISREG(info.st_mode) or info.st_nlink != 1 or not info.st_size:
        raise ValueError(f'Expected a nonempty regular file without aliases: {path}')
    return info


def staged(folder, name, mode):
    if (not stat.S_ISDIR(ordinary(folder).st_mode)
            or [entry.name for entry in folder.iterdir()] != [name]):
        raise ValueError(f'Expected only {name} in {folder}')
    path = folder / name
    info = regular(path)
    if os.name == 'posix' and stat.S_IMODE(info.st_mode) != mode:
        raise ValueError(f'Expected mode {mode:o} for {name}')
    return path.read_bytes()


def resources(pdfium, document):
    # Both inputs are optional for an ordinary launch but mandatory for this measurement.
    regular(pdfium)
    regular(document)
    # Catch swapped inputs and wrong CPU class before recording the manifest.
    # Only the native probe can establish PDFium and document compatibility.
    with pdfium.open('rb') as library, document.open('rb') as pdf:
        header = library.read(20)
        if header[:7] != b'\x7fELF\x02\x01\x01' or header[16:] != b'\x03\x00\x3e\x00':
            raise ValueError('Expected a Linux x86_64 shared library')
        if pdf.read(5) != b'%PDF-':
            raise ValueError('Expected a PDF document')
    root = Path(os.path.commonpath([pdfium.parent, document.parent]))

    def item(file, logical, load, fallback):
        return dict(path=logical, source=file.relative_to(root).as_posix(), load=load, component='pdf',
                    platform='linux', backend='vulkan', required=False, redistributable=False,
                    license='Local measurement only; redistribution not reviewed', fallback=fallback)

    entries = [item(pdfium, 'lib/libpdfium.so', 'external', 'Disable PDF rendering'),
               item(document, 'samples/studio.pdf', 'document', 'Show an empty PDF panel')]
    report = make_manifest(dict(schema=1, resources=entries), root, 'linux', 'vulkan', inventory=True)
    if report['totals']['present'] != 2:
        raise ValueError('Expected distinct, present PDFium and document inputs')
    return report


def inventory(runtime: Path, symbols: Path, pdfium: Path, document: Path) -> dict:
    """Check exact directory contents and separate, reproducible ZIPs. Not a redistribution grant."""
    if runtime == symbols or runtime.parent != symbols.parent:
        raise ValueError('Expected separate sibling runtime and symbols directories')
    run_zip, debug_zip = (runtime.parent / name for name in ('runtime.zip', 'symbols.zip'))
    for output in (run_zip, debug_zip):
        if os.path.lexists(output):
            raise FileExistsError(output)
    exe = staged(runtime, PROGRAM, 0o755)
    debug = staged(symbols, DEBUG, 0o644)
    identity, crc = verify_pair(exe, debug, DEBUG)
    if any(file.parent in (runtime, symbols) for file in (pdfium, document)):
        raise ValueError('PDFium and the test document must be external')
    report = resources(pdfium, document)
    loads = report['totals']['present_bytes_by_load']
    program = archive(run_zip, PROGRAM, 0o755, exe)
    separate = archive(debug_zip, DEBUG, 0o644, debug)
    if staged(runtime, PROGRAM, 0o755) != exe or staged(symbols, DEBUG, 0o644) != debug:
        raise ValueError('Staged files changed during inventory')
    return dict(mode='inventory', build_id=identity, debuglink_crc32=crc, runtime=program, symbols=separate,
                resources=report, runtime_bytes=len(exe), symbols_bytes=len(debug),
                external_bytes=loads['external'], document_bytes=loads['document'],
                with_provider_bytes=len(exe) + loads['external'],
                with_fixture_bytes=len(exe) + loads['external'] + loads['document'])
