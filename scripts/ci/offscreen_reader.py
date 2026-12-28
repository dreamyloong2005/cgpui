"""Read an external package once without reserving its maximum legal size."""
from io import BytesIO


def read_envelope(stream, limit):
    """Keep the limit+1 sentinel even when a blocking stream returns short reads."""
    remaining = limit + 1
    output = BytesIO()
    size = 4096
    while remaining:
        requested = min(size, remaining)
        block = stream.read(requested)
        if not isinstance(block, bytes) or len(block) > requested:
            raise ValueError('Invalid binary package read')
        if not block:
            break
        output.write(block)
        remaining -= len(block)
        if len(block) == size:
            size = 64 * 1024
    return output.getvalue()
