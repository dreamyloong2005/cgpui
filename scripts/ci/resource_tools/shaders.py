"""B3: bind the declared destination backend to the measured shader bytes."""
from hashlib import sha256
from pathlib import PurePosixPath

from offscreen_packages import FORMATS, checked_program


def shader_format(row):
    kinds = {FORMATS.get(PurePosixPath(name).suffix.lower()) for name in (row['path'], row.get('source', ''))}
    kinds.discard(None)
    if len(kinds) > 1:
        raise ValueError(f'{row["path"]}: conflicting shader package formats')
    return next(iter(kinds), None)


def shader_reader(row, backend):
    magic = shader_format(row)
    if not magic:
        return None

    def digest(stream):
        # Hash the verified snapshot, not a second read via the input path.
        data, stages = checked_program(stream, row['path'], magic)
        required = {'dx12': 'dx_vs', 'vulkan': 'vk_vs', 'metal': 'msl_vs'}.get(backend)
        if required not in stages:
            raise ValueError(f'{row["path"]}: missing shader target for {backend}')
        return sha256(data).hexdigest()

    return digest
