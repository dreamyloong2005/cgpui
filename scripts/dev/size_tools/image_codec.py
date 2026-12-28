"""B2's only optional package. Its two sources always live in src/renderer."""
import tomllib

MEMBER = 'packages/image-codec'
MANIFEST = MEMBER + '/mcpp.toml'
SOURCES = ('src/renderer/image_decode_stb.cpp', 'src/renderer/image_format_detection.cpp')


def declared(text, read):
    """Require one consistent workspace, renderer dependency and source assignment."""
    members = tomllib.loads(text)['workspace']['members']
    renderer = tomllib.loads(read('packages/renderer/mcpp.toml'))
    dependency = renderer.get('dependencies', {}).get('cgpui', {}).get('image-codec')
    if members.count(MEMBER) != int(dependency is not None):
        raise ValueError('inconsistent B2 image-codec workspace membership')
    sources = renderer['build']['sources']
    exclusions = ['!../../' + path for path in SOURCES]
    if (sources.count('../../src/renderer/*.cpp') != 1 or
            any(path[1:] in sources or sources.count(path) != int(dependency is not None) for path in exclusions)):
        raise ValueError('inconsistent B2 renderer image-codec sources')
    if dependency is None:
        return False
    if dependency != {'path': '../image-codec'}:
        raise ValueError('unexpected B2 image-codec dependency')
    leaf = tomllib.loads(read(MANIFEST))
    package = leaf.get('package', {})
    if (package.get('namespace') != 'cgpui' or package.get('name') != 'image-codec' or
            sorted(leaf.get('build', {}).get('sources', [])) != ['../../' + path for path in SOURCES]):
        raise ValueError('unexpected B2 image-codec package or sources')
    return True
