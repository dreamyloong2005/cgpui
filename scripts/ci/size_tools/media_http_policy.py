"""Transport ownership for default consumers and opt-in range tests. No tool execution."""
import re

RANGE_SOURCE = re.compile(r'/src/media/(?:byte_range|range_(?:avi|wave|mjpeg)|http_(?:range|avi|wave|mjpeg))/')
PROVIDERS = {
    'win32': re.compile(r'winhttp\.dll'),
    'linux': re.compile(r'libcurl(?:-[\w-]+)?\.so(?:\.\d+)*'),
    'darwin': re.compile(r'libcurl(?:\.\d+)*\.dylib'),
}
CURL_DLL = re.compile(r'(?:lib)?curl(?:[-_.][\w.-]+)?\.dll')


def reject_range_object(name, path):
    # Check the source directory, not common leaves like win32 or index.
    if RANGE_SOURCE.search(path.lower()):
        raise ValueError(f'{name}: misplaced optional range input: {path}')


def check_transport(name, libraries, *, target=None, symbols=None):
    """Require exactly one platform transport when opted in, none otherwise."""
    if target is not None and target not in PROVIDERS:
        raise ValueError(f'Unknown media transport platform: {target}')
    matches = []
    for path in libraries:
        leaf = path.replace('\\', '/').rsplit('/', 1)[-1].lower()
        if CURL_DLL.fullmatch(leaf) or any(pattern.fullmatch(leaf) for pattern in PROVIDERS.values()):
            matches.append((path, leaf))
    if target is None:
        if matches:
            raise ValueError(f'{name}: unexpected direct HTTP import: {matches[0][0]}')
    elif len(matches) != 1 or not PROVIDERS[target].fullmatch(matches[0][1]):
        raise ValueError(f'{name}: expected only the {target} HTTP provider, found {matches}')
    if symbols is not None:
        curl = {s: lib for s, lib in symbols.items() if s.startswith('_curl_')}
        if target == 'darwin':
            if '_curl_easy_perform' not in curl or set(curl.values()) != {matches[0][0]}:
                raise ValueError(f'{name}: missing or misattributed curl imports')
        elif curl:
            raise ValueError(f'{name}: unexpected direct curl symbol')
