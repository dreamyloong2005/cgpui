"""Synthetic mcpp macOS Ninja edges; no command, linker or binary is executed."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
from size_tools.darwin_edges import link_edges

MEDIA = 'bin/example-media/lab_media'
STUDIO = 'bin/example-studio/lab_studio'
APP = 'obj/cgpui_example-media/1a2b3c4d/main.o'
OTHER = 'obj/cgpui_example-studio/8a71bc00/main.o'
AUDIO = 'obj/cgpui_media-coreaudio/1234abcd/__ws/src/media/coreaudio/output.o'
VIDEO = 'obj/cgpui_media-mjpeg/abcd1234/__ws/src/media/mjpeg/jpeg_scan.o'
EXPECTED = {MEDIA: [VIDEO, APP, AUDIO], STUDIO: [OTHER, AUDIO, VIDEO]}
LINK = '$cxx @$out.rsp -o $out $ldflags $unit_ldflags'
WRAP = '$mcpp link-output --output $out --temporary -- '
CAP = '$mcpp __compiler-cap --sem .mcpp-sched --output $out -- '
FLAGS = ('-isysroot /SDK/MacOSX.sdk -fuse-ld=lld -mmacosx-version-min=26.0 '
         '-framework AudioToolbox -framework CoreAudio --ld-path=/usr/bin/ld')
RULE = ('rule cxx_link\n  command = ' + LINK + '\n  description = LINK $out\n'
        '  rspfile = $out.rsp\n  rspfile_content = $in_newline\n')
TOOLS = 'cxx = /usr/bin/clang++\nmcpp = /opt/mcpp/bin/mcpp\n'
FIRST = f'build {MEDIA} : cxx_link {VIDEO} {APP} {AUDIO}'
LAST = f'build {STUDIO} : cxx_link {OTHER} {AUDIO} {VIDEO}'
GRAPH = TOOLS + RULE + FIRST + '\n' + LAST + '\n'


class DarwinLinkEdges(unittest.TestCase):
    def reject(self, graph):
        self.assertNotEqual(graph, GRAPH)
        with self.assertRaises(ValueError):
            link_edges(graph, set(EXPECTED))

    def test_mcpp_direct_temporary_and_compiler_cap_rules(self):
        for prefix in ('', WRAP, CAP + WRAP):
            graph = GRAPH.replace(LINK, prefix + LINK)
            for flags in ('', 'ldflags = ' + FLAGS + '\n'):
                text = flags + graph.replace(FIRST, FIRST + '\n  unit_ldflags = -lc++')
                text = text.replace(LAST, LAST + '\n  ldflags = ' + FLAGS)
                with self.subTest(prefix=prefix, flags=flags):
                    self.assertEqual(link_edges(text, set(EXPECTED)), EXPECTED)
                    self.assertEqual(link_edges(text, {MEDIA}), {MEDIA: EXPECTED[MEDIA]})

    def test_order_repetitions_across_programs_and_non_link_dependencies(self):
        graph = GRAPH.replace('  description = LINK $out\n', '')
        graph = graph.replace(FIRST, FIRST + ' | runtime/stamp || phony')
        graph = graph.replace(LAST, LAST + ' || runtime/normal')
        self.assertEqual(link_edges(graph, set(EXPECTED)), EXPECTED)
        init = 'obj/mcpp_ios_init.o'
        graph = graph.replace(VIDEO, init + ' ' + VIDEO, 1)
        self.assertEqual(link_edges(graph, {MEDIA}), {MEDIA: [init, *EXPECTED[MEDIA]]})

    def test_require_referenced_tool_and_schedule_bindings(self):
        graph = GRAPH.replace(LINK, CAP.replace('.mcpp-sched', '$sched_dir') + WRAP + LINK)
        self.reject(graph)
        self.reject('sched_dir = other\n' + graph)
        configured = 'sched_dir = .mcpp-sched\n' + graph
        self.assertEqual(link_edges(configured, set(EXPECTED)), EXPECTED)
        for tool in TOOLS.splitlines(keepends=True):
            self.reject(configured.replace(tool, ''))

    def test_require_exact_rule_and_response_content(self):
        for old, new in ((RULE, ''), (RULE, RULE * 2), ('rspfile = $out.rsp', 'rspfile = other.rsp'),
                         ('$in_newline', '$in'), ('$in_newline', '$in_newline extra.o'),
                         ('$in_newline', '@extra.rsp'), ('$in_newline', '$in_newline\n  rspfile = $out.rsp')):
            with self.subTest(replacement=new):
                self.reject(GRAPH.replace(old, new))
        for command in ('echo ' + LINK, LINK + ' @other.rsp', LINK + ' extra.o',
                        WRAP.replace('--temporary', '--alternate') + LINK,
                        CAP.replace('.mcpp-sched', 'other') + WRAP + LINK,
                        LINK.replace('@$out.rsp', '$in'), LINK.replace('$unit_ldflags', '$extra')):
            with self.subTest(command=command):
                self.reject(GRAPH.replace(LINK, command))

    def test_require_exact_output_and_one_link_per_target(self):
        for altered in ('', FIRST + '\n' + FIRST, FIRST.replace(MEDIA, MEDIA + '_probe'),
                        FIRST.replace(MEDIA, 'bin/other/lab_media'), FIRST.replace('cxx_link', 'phony'),
                        f'build {MEDIA} : cxx_link', f'build {MEDIA} : cxx_link || runtime/stamp'):
            with self.subTest(edge=altered):
                self.reject(GRAPH.replace(FIRST, altered))
        for directive in ('include extra.ninja', 'subninja other.ninja'):
            self.reject(directive + '\n' + GRAPH)

    def test_reject_noncanonical_or_repeated_explicit_inputs(self):
        for path in (VIDEO, AUDIO, '/tmp/a.o', 'obj/../a.o', 'obj/a/../b.o', 'obj/a/./b.o',
                     'obj/a//b.o', 'obj/a\\b.o', 'obj/a/$name.o', 'bin/pkg/a.o', 'obj/mcpp_ios_init.o',
                     'obj/a/b.obj', 'obj/a/b.a', 'obj/a/b.dylib', '@extra.rsp', '-lOther'):
            with self.subTest(path=path):
                self.reject(GRAPH.replace(APP, path))

    def test_hidden_inputs_are_not_counted_as_runtime_files(self):
        for separator in (' | ', ' || '):
            for value in ('obj/other/x.o', 'hidden.obj', 'libhidden.a', 'extra.rsp', '@more'):
                with self.subTest(separator=separator, value=value):
                    self.reject(GRAPH.replace(LAST, LAST + separator + value))

    def test_no_objects_from_tool_overrides_or_extra_link_options(self):
        for tool in ('/usr/bin/clang++', '/opt/mcpp/bin/mcpp'):
            for extra in (' @extra.rsp', ' obj/a/b.o'):
                self.reject(GRAPH.replace(tool, tool + extra))
        for flag in ('@extra.rsp', 'obj/a/b.o', 'libhidden.a', '-filelist other.txt',
                     '-Xlinker other.o', '-Wl,-force_load,libhidden.a', '$injected'):
            for key in ('ldflags', 'unit_ldflags'):
                with self.subTest(flag=flag, key=key):
                    setting = f'{key} = {flag}\n'
                    self.reject(setting + GRAPH)
                    self.reject(GRAPH + '  ' + setting)


if __name__ == '__main__':
    unittest.main()
