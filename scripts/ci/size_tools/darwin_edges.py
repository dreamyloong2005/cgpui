"""Read mcpp's Darwin cxx_link response inputs, not retained symbols or byte costs."""
import re
import shlex

from .studio_ninja import bindings

DRIVER = '$cxx @$out.rsp -o $out $ldflags $unit_ldflags'
PUBLISH = '$mcpp link-output --output $out --temporary -- '
CAP = '$mcpp __compiler-cap --sem .mcpp-sched --output $out -- '
TOOLS = {'mcpp': 'mcpp', 'cxx': 'clang++'}
PATH = re.compile(r'(?:[\w+.-]+/)*[\w+.-]+', re.ASCII)
OBJECT = re.compile(r'obj/(?:[\w+-][\w+.-]*/)*[\w+-][\w+.-]*\.o', re.ASCII)
SHIM = 'obj/mcpp_ios_init.o'


def _rule(values):
    cmd = ' '.join(values.get('command', '').split())
    caps = ('', CAP, CAP.replace('.mcpp-sched', '$sched_dir'))
    if (cmd not in (DRIVER, *(prefix + PUBLISH + DRIVER for prefix in caps))
            or values.get('rspfile') != '$out.rsp' or values.get('rspfile_content') != '$in_newline'
            or values.keys() - {'command', 'rspfile', 'rspfile_content', 'description'}):
        raise ValueError('Unsupported Darwin cxx_link rule')
    return {key for key in ('mcpp', 'cxx', 'sched_dir') if '$' + key in cmd}


def _words(value):
    # Parse argument quoting only. No shell expansions or indirect inputs.
    if re.search(r'[$@;|&<>\\\x60\n\r]', value):
        raise ValueError('Unexpected expansion or response file in Darwin link')
    return shlex.split(value)


def _relative(path):
    return PATH.fullmatch(path) and not {'.', '..'}.intersection(path.split('/'))


def _absolute(path):
    return (re.fullmatch(r'/[\w+./ -]+', path, re.ASCII) and '..' not in path.split('/')
            and not path.lower().endswith(('.o', '.obj', '.rsp', '.dylib')))


def _flags(value):
    words = iter(_words(value))
    for word in words:
        if word in ('-lc++', '-lSystem', '-lobjc', '-lc++abi', '-stdlib=libc++',
                    '-fuse-ld=lld', '--ld-path=/usr/bin/ld', '-flto', '-s', '-gz=zlib', '-Wl,-dead_strip'):
            continue
        if re.fullmatch(r'-mmacosx-version-min=[0-9]+(?:\.[0-9]+){0,2}', word):
            continue
        if word == '-arch' and next(words, '') == 'arm64':
            continue
        if word == '-framework' and re.fullmatch(r'[A-Za-z][A-Za-z0-9_]*', next(words, '')):
            continue
        if word == '-isysroot':
            path = next(words, '')
            if _absolute(path) and path.endswith('.sdk'):
                continue
        if word.startswith(('-B/', '-L/', '-F/', '-resource-dir=/')):
            path = word[word.index('/'):]
            if _absolute(path) and not path.endswith('.a'):
                continue
        # mcpp's self-contained libc++ variant names the two archives by path.
        if word == '-nostdlib++':
            for leaf in ('/libc++.a', '/libc++abi.a'):
                option = next(words, '')
                archive = option.removeprefix('-Wl,-load_hidden,')
                if option == archive or not _absolute(archive) or not archive.endswith(leaf):
                    raise ValueError('Unexpected hidden Darwin archive')
            continue
        raise ValueError(f'Unsupported Darwin linker option: {word}')


def _inputs(words):
    # Ninja expands $in_newline from explicit inputs only. Build prerequisites
    # cannot stand in for a missing object, nor smuggle in another link input.
    explicit = []
    group = 0
    empty = True
    for word in words:
        if word in ('|', '||'):
            if empty or len(word) <= group:
                raise ValueError('Malformed Darwin prerequisites')
            group, empty = len(word), True
            continue
        empty = False
        if not group:
            if not OBJECT.fullmatch(word) or (word == SHIM and explicit):
                raise ValueError(f'Invalid Darwin object: {word}')
            explicit.append(word)
        elif (not _relative(word)
              or word.lower().endswith(('.o', '.obj', '.a', '.dylib', '.so', '.rsp', '.lib'))):
            raise ValueError(f'Unexpected Darwin prerequisite: {word}')
    if empty or explicit == [SHIM] or len(explicit) != len(set(explicit)):
        raise ValueError('Empty or duplicate Darwin link inputs')
    return explicit


def link_edges(graph: str, targets: set[str]) -> dict[str, list[str]]:
    """Only literal paths and mcpp's single, self-contained response rule."""
    if not targets or any(not t.startswith('bin/') or not _relative(t) for t in targets):
        raise ValueError('Expected literal Darwin bin targets')
    lines = [s for s in graph.splitlines() if s.strip() and not s.lstrip().startswith('#')]
    seen, result, required = set(), {}, set()
    for i, line in enumerate(lines):
        if (line.endswith('$') or '\t' in line or re.match(r'\s*(include|subninja)\s', line)):
            raise ValueError('Expected a self-contained mcpp graph')
        setting = re.fullmatch(r'(cxx|mcpp|sched_dir|ldflags|unit_ldflags)\s*=\s*(.*)', line)
        if setting:
            key, value = setting.groups()
            if key in seen or result:
                raise ValueError(f'Duplicate or late Darwin binding: {key}')
            seen.add(key)
            if key == 'sched_dir':
                if value != '.mcpp-sched':
                    raise ValueError('Unexpected mcpp scheduling directory')
            elif key in TOOLS:
                words = _words(value)
                if len(words) != 1 or not _absolute(words[0]) or words[0].split('/')[-1] != TOOLS[key]:
                    raise ValueError(f'Unsupported Darwin tool binding: {key}')
            else:
                _flags(value)
        if line.lstrip().startswith('rule ') and line.split() == ['rule', 'cxx_link']:
            if required or line != 'rule cxx_link':
                raise ValueError('Duplicate or unsupported Darwin cxx_link rule')
            required = _rule(bindings(lines, i + 1))
        if not line.startswith('build '):
            continue
        outputs, sep, edge = line[6:].partition(':')
        names = outputs.split()
        for output in names:
            if output.startswith(('bin/', './bin/')) and not _relative(output):
                raise ValueError('Noncanonical Darwin output')
        if not targets.intersection(names):
            continue
        name = names[0]
        words = edge.split()
        if (not required or required - seen or len(names) != 1 or name in result or not sep
                or words[:1] != ['cxx_link']):
            raise ValueError(f'Duplicate or unsupported Darwin output: {name}')
        local = bindings(lines, i + 1)
        if local.keys() - {'ldflags', 'unit_ldflags', 'c_ldflags'}:
            raise ValueError(f'Unexpected Darwin link bindings: {name}')
        for value in local.values():
            _flags(value)
        result[name] = _inputs(words[1:])
    if result.keys() != targets:
        raise ValueError(f'Missing Darwin outputs: {sorted(targets - result.keys())}')
    return result
