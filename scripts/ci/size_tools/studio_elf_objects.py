"""Stable object identities and GCC plugin evidence, independent of temporary directories."""
import re

from .svg_elf_symbols import section_table

OBJECT = re.compile(r'([^\s()]+\.a)\([^\s()]+\.oS?\)|[^\s()]+\.o')
PARTITION = re.compile(r'/(?:[^/\s]+/)+cc[\w-]+\.ltrans(\d+)\.ltrans\.o')


def normalized(path):
    # mcpp gives packages different instance IDs when absolute build flags change.
    return re.sub(r'^obj/([\w-]+)/[0-9a-f]{8}/', r'obj/\1/', path)


def owner(path):
    match = OBJECT.fullmatch(path)
    if not match:
        raise ValueError('Unsupported object or archive member')
    if match[1]:
        return match[1], path
    # The optimizer combines many translation units. Do not assign the resulting
    # code to the original packages, or expose the random temporary names.
    partition = PARTITION.fullmatch(path)
    if partition:
        return '<gcc-lto>', f'<gcc-lto>/partition-{partition[1]}'
    if '.ltrans' in path:
        raise ValueError('Unrecognized GCC LTO partition')
    pieces = path.split('/')
    if len(pieces) > 2 and pieces[0] == 'obj':
        return 'obj/' + pieces[1], normalized(path)
    return '<other-direct>', path


def plugin_input(data):
    """Observe GCC LTO options and IR in actual object files, not just compile flags."""
    present = options = ir = False
    for name, kind, offset, size in section_table(data):
        if not name.startswith(b'.gnu.lto_'):
            continue
        present = True
        # A translation unit without exported symbols can have an empty GCC
        # plugin symtab. It must still supply nonempty declarations and opts.
        symtab = re.fullmatch(rb'\.gnu\.lto_\.symtab\.[0-9a-f]+', name)
        if kind != 1 or (not size and not symtab):
            raise ValueError('Malformed GCC LTO section')
        if name == b'.gnu.lto_.opts':
            if options or b"'-flto'" not in data[offset:offset + size]:
                raise ValueError('Missing or ambiguous GCC LTO options')
            options = True
        elif re.fullmatch(rb'\.gnu\.lto_\.decls\.[0-9a-f]+', name):
            ir = True
    if present and not (ir and options):
        raise ValueError('Incomplete GCC LTO object')
    return ir
