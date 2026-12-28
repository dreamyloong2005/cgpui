#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
using Tokens = std::initializer_list<std::string>;

void check(const std::string& file, int limit, Tokens required, Tokens forbidden = {}) {
  std::ifstream input(std::filesystem::path(CGPUI_SOURCE_ROOT) / file);
  const std::string text(std::istreambuf_iterator<char>{input}, {});
  if (text.empty() || std::ranges::count(text, '\n') + !text.ends_with('\n') > limit)
    throw std::runtime_error("Missing or oversized: " + file);
  for (const auto& token : required)
    if (!text.contains(token)) throw std::runtime_error(file + " missing " + token);
  for (const auto& token : forbidden)
    if (text.contains(token)) throw std::runtime_error(file + " depends on " + token);
}

void profiles() {
  const std::string tools = "scripts/ci/size_tools/";
  const std::string leaf = tools + "studio_msvc_";
  check("mcpp.toml", 110, {}, {"ship-size", "ship-gw", "ship-lto", "ship-lines"});
  check("scripts/ci/studio_msvc_profiles.py", 105,
        {"prepare(", "build(", "inspect(", "comparison.compare(", "studio_msvc_playback.playback(", "--configure-only",
         "--timing", "--link-costs", "--text-ranges", "--scratch-build", "destination(", "collect("},
        {"subprocess.run(", "json.load", "build.ninja", "ZipFile", "from studio_msvc import", "replay_map("});
  check(tools + "studio_sources.py", 40, {"def selected(", "credential"}, {"subprocess"});
  check(leaf + "files.py", 45, {"file_digest(", "def save(", "open('xb')"}, {"subprocess"});
  check(tools + "studio_elf_source.py", 145, {"studio_sources import"});
  check(leaf + "scratch.py", 60,
        {"def scratch_destination(", "def siblings(", "trial_name(", "GetDriveTypeW(", "FILE_ATTRIBUTE_REPARSE_POINT",
         "parent.is_relative_to(checkout)"},
        {"subprocess", "mkdir(", "open(", "unlink("});
  check(leaf + "source.py", 130,
        {"studio_sources import", "scratch_destination(", "third_party/plutovg", "dialect_cxxflags", "inputs.json", "def check("},
        {"--profile", "shell=True"});
  check(leaf + "build.py", 95, {"scripts/dev/build.ps1", "select_artifacts(", "--configure-only", "parse_build(",
                               "ninja_log_sha256=digest("},
        {"shell=True", "proc.stdout.decode", "windows.inspect"});
  check(tools + "studio_ninja.py", 95, {"check_toolchain(", "/LTCG", "unit_ldflags"}, {"subprocess"});
  check(tools + "svg_stage.py", 135, {"def configured_edges(", "def probe_edges(", "def _studio_inputs("});
  const Tokens offline{"subprocess", "ctypes", "shell=True"};
  check("scripts/ci/studio_msvc_recheck.py", 80,
        {"--profiles-sha256", "siblings(", "reinspect(", "diagnostics=out", "restage(", "playback("},
        {"subprocess.run(", "build(", "prepare(", "json.load", "verify_runtime(", "replay_map("});
  check(leaf + "recheck.py", 80,
        {"def reinspect(", "ninja_log_sha256", "inspect(", "fingerprint(", "verified.json", "verify_existing=True",
         "comparison.compare(", "def restage(", "check_files(", "profiles_sha256="}, offline);
  check(leaf + "playback.py", 45,
        {"verify_runtime(", "measure(", "check_files(", "runtime_sha256=", "profiles_sha256="}, offline);
  check(leaf + "inputs.py", 160, {"all_commands(", "common_commands(", "inspect_inputs("}, offline);
  check(leaf + "commands.py", 120, {"def normalized(", "def selected(", "def index(", "def signature("}, offline);
  check(leaf + "objects.py", 125, {"object_kinds(", "LTCG_ID", ".cil$", "0x8664", "sha256("}, offline);
  check(leaf + "evidence.py", 135, {"ordered_links(", "all_commands(", "object_kinds(", "timings(",
                                  "# ninja log v6", "# ninja log v7", "ninja_log_version", "previous_end"}, offline);
  check(leaf + "compare.py", 110, {"paired(", "single_executable(", "direct_imports", "exe_saved_bytes",
                                  "normalized_zip_saved_bytes", "pe_diff(", "BytesIO("}, offline);
  check(tools + "studio_codec_pair.py", 135,
        {"codec_owners(", "def compilations(", "def restore_order(", "def links(", "pe_diff("}, offline);
  check("scripts/ci/studio_codec_compare.py", 115,
        {"inspect(", "probe_edges(", "verify_relink(", "pair.sources(", "pair.compilations(", "pair.links(",
         "pair.restore_order(", "release_accepted=False"}, {"subprocess", "shell=True", "verify_runtime("});
  check("tests/ci/studio_codec_pair_test.py", 120, {"pair.compilations(", "pair.restore_order(", "pair.delta("});
  check(tools + "studio_pe.py", 100, {"def normalized_image(", "def verify_relink("}, offline);
  check(leaf + "costs.py", 100, {"ordered_links(", "replay_map(", "verify_relink(", "save_map(", "check_files(",
                                "profiles_sha256", "map_gz_sha256", "describe(original, mapping, edge.objects"},
        {"subprocess", "ctypes", "json.load", "verify_runtime(", "OpenProcess"});
  check(leaf + "link.py", 125, {"timed_link(", "replay_map(", "save_map(", "LTCG_PROGRESS"});
  check(tools + "studio_symbols.py", 115, {"cil_function_rows", "CIL module"}, offline);
  check(leaf + "ranges.py", 120, {"def text_ranges(", "stamp_offsets(", "sections(", "RUNTIME_FUNCTION"}, offline);
  check(leaf + "text.py", 100, {"text_ranges(", "direct_objects(", "functions(", "outside_ranges_bytes",
                               "direct_bytes_by_package", "shared_entry", "interior_entry"}, offline);
  check(tools + "studio_timing.py", 100, {"def stages(", "def summarize(", "def interleave("},
        {"subprocess", "ctypes", "studio_elf", "studio_msvc"});
  check(tools + "studio_elf_timing.py", 80, {"studio_timing.interleave(", "create_home=True"});
  check(leaf + "timing.py", 130, {"Launch(", "studio_timing.interleave(", "paired_median_delta", "runtime.probe("},
        {"subprocess", "studio_elf", "ctypes"});
  check("tests/ci/studio_timing_test.py", 120, {"unittest"});
  for (const auto* unit : {"source", "scratch", "build", "compile", "ninja", "objects", "evidence",
                           "compare", "profiles", "recheck", "timing", "costs", "ranges", "text"})
    check(std::string("tests/ci/studio_msvc_") + unit + "_test.py", 165, {"unittest"});
}

void debug_symbols() {
  const std::string tools = "scripts/ci/size_tools/";
  const std::string leaf = tools + "studio_msvc_";
  const Tokens offline{"subprocess", "ctypes", "shell=True"};
  const Tokens no_launch{"subprocess.run(", "build.ninja", "replay_map(", "verify_runtime(", "crash_run", "observe("};
  check("scripts/ci/studio_msvc_debug.py", 75,
        {"siblings(", "--inputs-sha256", "prepare(", "build(", "inspect(", "verified.json"}, no_launch);
  check("scripts/ci/studio_msvc_pdb.py", 45,
        {"common.verified(", "links.measure(", "links.verify(", "source-lines.json"}, no_launch);
  check(leaf + "debug_source.py", 80,
        {"selected(", "check(", "parent_inputs_sha256=", "dialect_cxxflags", "cflags", "/Z7"}, offline);
  check(leaf + "debug_trial.py", 80,
        {"--profiles-sha256", "--build-sha256", "siblings(", "pair.match(", "check_objects(", "pair.unchanged("},
        no_launch);
  check(leaf + "debug_pair.py", 105,
        {"compare.paired(", "inventory(", "inspect(", "verify_existing=True", "ordered_links(", "fingerprint("}, offline);
  check(leaf + "codeview.py", 115,
        {"_header(raw, 0x8664)", ".debug$T", ".debug$S", "0xf2", "sha256(raw)", "objects_with_lines",
         "line_subsections"}, offline);
  check(leaf + "debug_links.py", 95,
        {"link(", "pe_diff(", "external_pdb=", "line_source=", "check_files(", "missing_rejected"}, offline);
  check(tools + "studio_archive.py", 80, {"validate_path(", "ZIP_DEFLATED", "def recover(", "def unpack("}, offline);
  check(tools + "studio_elf_stack.py", 125, {"studio_archive import unpack"}, {"ZipFile("});
  check(tools + "studio_elf_bundle.py", 145, {"studio_archive import archive"}, {"ZipFile("});
  check(leaf + "bundle.py", 75,
        {"runtime.zip", "symbols.zip", "archive(", "unpack(", "def restored(", "def verify("}, offline);
  check(leaf + "lines.py", 100,
        {"addresses(", "isolated(", "--no-inlines", "DockHost::paint", "Panels::paint", "source_lines=True",
         "source_sha256="}, offline);
  check("scripts/ci/studio_msvc_crash.py", 70,
        {"required=True", "common.verified(", "link.prepare(", "probe.observe(", "frames.locate(", "isolated(",
         "frames.check_lines(", "link.verify(", "controlled-exception.json"}, {"subprocess.run(", "replay_map("});
  check(leaf + "crash_build.py", 115,
        {"scripts/dev/build.ps1", "check_objects(", "inspect(", "MCPP_JOBS", "MCPP_OFFLINE", "tool_ids("},
        {"shell=True", "replay_map(", "observe("});
  check(leaf + "crash_graph.py", 100,
        {"check_toolchain(", "cxx_archive", "cxx_object", "normalized(", "_actions(", "/Z7", "/MT", "/DNDEBUG", "/O2"},
        offline);
  check(leaf + "crash_link.py", 100,
        {"lab_dock", "replay_map(", "public_addresses(", "verify_pdb(", "normalized("}, offline);
  check(leaf + "crash_frames.py", 105,
        {"exception_table(", "chain(", "public_addresses(", "bisect_left(", "pc - 1", "armed = true;",
         "source_sha256="}, offline);
  check(leaf + "unwind.py", 55,
        {"UNW_FLAG_CHAININFO", "mapped(", "bisect_left(", "parent >= start", "entries.get(parent)"}, offline);
  check(leaf + "crash_run.py", 80,
        {"--controlled-exception", "CGPUI_STUDIO_CRASH_PROBE", "digest(exe)", "subprocess.run(", "parse("},
        {"shell=True", "ctypes", "OpenProcess", "replay_map(", "llvm-symbolizer"});
  const Tokens private_only{"OpenProcess", "MiniDump", "CreateProcess", "DebugActiveProcess", "WriteProcessMemory"};
  check(tools + "studio_crash_unwind.hpp", 15, {"probe_exception_code", "install_filter("}, private_only);
  check(tools + "studio_crash_unwind.cpp", 100,
        {"SetUnhandledExceptionFilter(", "RtlVirtualUnwind(", "RtlLookupFunctionEntry(", "fault->ContextRecord"},
        private_only);
  check(tools + "studio_crash_probe.cpp", 80,
        {"CGPUI_STUDIO_CRASH_PROBE", "--controlled-exception", "RaiseException(", "host.paint(", "install_filter("},
        private_only);
  for (const auto* unit : {"debug", "debug_pair", "debug_links", "lines", "codeview", "bundle",
                           "crash_build", "crash_frames", "crash_run", "crash"})
    check(std::string("tests/ci/studio_msvc_") + unit + "_test.py", 165, {"unittest"});
}
} // namespace

int main() try {
  profiles();
  debug_symbols();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
