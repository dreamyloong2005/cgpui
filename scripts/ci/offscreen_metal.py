"""Metal source envelope shared by external S1 and S3-S5 shader package audits."""

METAL_GRAPHICS = ('msl_vs', 'msl_ps')
METAL_COMPUTE = ('msl_cs', *METAL_GRAPHICS)


def check_metal_stage(stage, name, package, group, magic):
    text = stage.decode('utf-8')
    if '\0' in text or not text.startswith('#include <metal_stdlib>'):
        raise ValueError(f'{package}: invalid Metal source in {name}')
    if name == 'msl_cs':
        # Match the dispatch-width symbol at the first argument list after
        # the kernel attribute, never another function later in the source.
        declaration = text.partition('[[kernel]]')[2]
        entry, paren, _ = declaration.partition('(')
        if not paren or '[[kernel]]' in declaration or not entry.endswith(f' compute_main_{group}'):
            raise ValueError(f'{package}: invalid Metal kernel or group size')
    else:
        kind = 'vertex' if name == 'msl_vs' else 'fragment'
        if f' {kind}_main(' not in text.partition(f'[[{kind}]]')[2]:
            raise ValueError(f'{package}: invalid Metal source in {name}')
    if magic in (b'CGMP', b'CGGM'):
        sampled = magic == b'CGGM' and name == 'msl_ps'
        if ('[[sampler(' in text or text.count('[[texture(') != int(sampled) or
                sampled and ('[[texture(0)]]' not in text or '.read(' not in text)):
            raise ValueError(f'{package}: invalid Metal mesh input in {name}')
