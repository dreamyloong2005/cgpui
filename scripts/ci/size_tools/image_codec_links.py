"""Keep the historical renderer pair and the extracted still-image codec disjoint."""
import re

LEAF = 'cgpui_image-codec'
STEMS = ('image_decode_stb', 'image_format_detection')


def _pair(paths, suffix):
    filenames = {f'{stem}.{suffix}' for stem in STEMS}
    return sorted(path for path in paths if path.startswith(f'obj/{LEAF}/')
                  or path.rsplit('/', 1)[-1].lower() in filenames)


def codec_owners(name, paths, suffix):
    """Return only the additional owner required by this explicit mcpp link."""
    candidates = _pair(paths, suffix)
    if len(candidates) != len(STEMS):
        raise ValueError(f'{name}: expected exactly one image codec pair: {candidates}')
    # Both objects must come from the same package instance. A matching basename
    # in another directory or an unrelated input under the leaf is not evidence.
    directory = candidates[0].rsplit('/', 1)[0]
    match = re.fullmatch(rf'obj/(cgpui_renderer|{LEAF})/[0-9a-f]{{8}}/__ws/src/renderer', directory)
    if not match or candidates != [f'{directory}/{stem}.{suffix}' for stem in STEMS]:
        raise ValueError(f'{name}: unexpected image codec inputs: {candidates}')
    return {LEAF} if match[1] == LEAF else set()


def check_codec_layout(owners):
    """A single graph or stored Lab inventory cannot mix the two layouts."""
    if not any(LEAF in row for row in owners.values()):
        return set()
    for name, row in owners.items():
        if row.get(LEAF) != len(STEMS):
            raise ValueError(f'{name}: inconsistent image codec ownership')
    return {LEAF}


def codec_links(edges):
    check_codec_layout({name: edge.owners for name, edge in edges.items()})
    # Equal owner counts can still refer to different package instances.
    if len({tuple(_pair(edge.objects, 'obj')) for edge in edges.values()}) > 1:
        raise ValueError('Inconsistent image codec instances across MSVC links')
    return edges
