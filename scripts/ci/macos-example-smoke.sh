#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd -P)"
source "$repo_root/scripts/ci/macos-dependencies.sh"
cgpui_require_macos_arm64
# mcpp reads MACOSX_DEPLOYMENT_TARGET as the minimum macOS of what it links
# (mcpp docs 04, macos_deployment_target); the xmake script passed it as
# --target_minver="$MACOSX_DEPLOYMENT_TARGET".
if [[ "${MACOSX_DEPLOYMENT_TARGET:-}" != "26.0" ]]; then
  echo "MACOSX_DEPLOYMENT_TARGET must be 26.0" >&2
  exit 3
fi
cd "$repo_root"
# mcpp runs the programs it builds, and test names are those of tests/platform,
# tests/renderer, tests/ui and examples/hello_window.
mcpp="${MCPP:-mcpp}"

while IFS= read -r target; do
  [[ -z "$target" || "$target" == \#* ]] && continue
  if [[ ! "$target" =~ ^api_parity_[a-z0-9_]+$ ]]; then
    echo "invalid example target: $target" >&2
    exit 3
  fi
  if [[ "$target" == "api_parity_hello_world" ]]; then
    CGPUI_EXIT_AFTER_FIRST_FRAME=1 "$mcpp" run -p examples/api_parity "$target"
  else
    "$mcpp" run -p examples/api_parity "$target"
  fi
done < "$repo_root/scripts/ci/example-targets.txt"

# Native smoke programs registered in the current suite manifests.
# Recorded results and their scope are in docs/macos-validation.md.
"$mcpp" test -p tests/platform macos_example_smoke_test
"$mcpp" test -p tests/renderer metal_bootstrap_test
"$mcpp" test -p tests/renderer metal_primitive_pixel_test
"$mcpp" test -p tests/renderer metal_text_image_pixel_test
"$mcpp" test -p tests/renderer metal_clip_transform_pixel_test
"$mcpp" test -p tests/renderer metal_effect_pixel_test
"$mcpp" test -p tests/renderer metal_backdrop_blur_pixel_test
"$mcpp" test -p tests/filters
"$mcpp" run -p tests/filters lab_filter_probe -- metal
"$mcpp" test -p tests/meshes
"$mcpp" test -p tests/compute
"$mcpp" test -p tests/render_graph
"$mcpp" test -p tests/native_metal
"$mcpp" test -p tests/native_pass
MTL_DEBUG_LAYER=1 "$mcpp" run -p tests/native_pass lab_native_probe -- metal
"$mcpp" test -p tests/external_metal
MTL_DEBUG_LAYER=1 "$mcpp" run -p tests/external_metal lab_metal_external_probe -- metal
MTL_DEBUG_LAYER=1 "$mcpp" run -p tests/external_metal lab_metal_external_probe -- metal --queue
"$mcpp" test -p tests/platform macos_input_event_test
"$mcpp" test -p tests/platform macos_text_input_test
"$mcpp" test -p tests/platform macos_platform_services_test
"$mcpp" test -p tests/platform macos_accessibility_test
for smoke in \
  macos_first_frame \
  macos_resize_after_first_frame \
  macos_demo_smoke_flow \
  macos_close_after_first_frame; do
  "$mcpp" test -p examples/hello_window "$smoke"
done

printf '%s\n' "macOS example and smoke matrix passed"
