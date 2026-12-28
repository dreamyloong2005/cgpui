"""Inventory one ELF, not its external assets, dynamic libraries or an installer."""
from hashlib import sha256
from io import BytesIO

from .consumers import single_executable
from .svg_elf_symbols import section_table


def footprint(data, filename):
    sizes = {}
    zero_fill = {}
    spans = []
    for raw, kind, offset, size in section_table(data):
        name = raw.decode('ascii')
        if not name or not kind or name in sizes or name in zero_fill:
            raise ValueError('Ambiguous ELF section accounting')
        if kind == 8:  # SHT_NOBITS, including .bss and thread-local .tbss
            zero_fill[name] = size
        else:
            sizes[name] = size
            if size:
                spans.append((offset, offset + size))
    end = 64
    for start, stop in sorted(spans):
        if start < end:
            raise ValueError('Overlapping file-backed ELF sections')
        end = stop
    if not sizes.get('.text'):
        raise ValueError('No executable ELF text')
    archive = BytesIO()
    single_executable(archive, filename, data)
    return dict(file_sections=sizes, nobits=zero_fill, non_section_bytes=len(data) - sum(sizes.values()),
                exe_zip_bytes=archive.tell(), exe_zip_sha256=sha256(archive.getbuffer()).hexdigest())
