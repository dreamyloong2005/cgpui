"""Bound each Chromium document without splitting a fixture or changing its mode."""


def batches(fixtures):
    # Keep an oversized tree intact: descendants and selectors share a document.
    start = count = 0
    for i, fixture in enumerate(fixtures):
        size = len(fixture.get("nodes", ()))
        if i > start and (i - start >= 256 or count + size > 2048):
            yield fixtures[start:i]
            start = i
            count = 0
        count += size
    if start < len(fixtures):
        yield fixtures[start:]
