#!/usr/bin/env bash
# Build the SDK from a clean checkout. Set CGPUI_SDK_KEEP_BUILD=1 to retain the workspace.
set -euo pipefail

if [[ "$(uname -s)" != "Linux" ]]; then
  echo "linux-sdk-package.sh requires Linux" >&2
  exit 2
fi
mode="${1:-}"
case "$mode" in
  debug|release) ;;
  *)
    echo "usage: linux-sdk-package.sh <debug|release> [--with-tools] [--with-widgets] [--with-content] [--with-offscreen]" >&2
    exit 2
    ;;
esac
shift
tool_arg="" widget_arg="" content_arg="" offscreen_arg=""
for flag in "$@"; do
  if [[ "$flag" == --with-tools && -z "$tool_arg" ]]; then
    tool_arg=$flag
  elif [[ "$flag" == --with-widgets && -z "$widget_arg" ]]; then
    widget_arg=$flag
  elif [[ "$flag" == --with-content && -z "$content_arg" ]]; then
    content_arg=$flag
  elif [[ "$flag" == --with-offscreen && -z "$offscreen_arg" ]]; then
    offscreen_arg=$flag
  else
    echo "expected [--with-tools] [--with-widgets] [--with-content] [--with-offscreen] without duplicates" >&2
    exit 2
  fi
done
variant="$mode${tool_arg:+-tools}${widget_arg:+-widgets}${content_arg:+-content}${offscreen_arg:+-offscreen}"

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd -P)"
script_dir="$repo_root/scripts/ci"
output_root="$repo_root/build/release/ide-workbench"
work_relative="build/release/ide-workbench/.build-linux-$variant"
work_root="$repo_root/$work_relative"
package_name="cgpui-sdk-linux-x86_64-$variant"
final_package="$output_root/linux-$variant"
archive="$output_root/$package_name.tar.gz"
for path in "$work_root" "$final_package" "$archive" "$archive.sha256"; do
  if [[ -L "$path" || "$(realpath -m -- "$path")" != "$path" ]]; then
    echo "SDK output cannot traverse a symlink: $path" >&2
    exit 2
  fi
done

python3 "$script_dir/sdk-package.py" check-clean --repo-root "$repo_root"
"$script_dir/linux-package.sh" "$mode" "$work_relative"

source "$script_dir/linux-dependencies.sh"
cgpui_configure_linux_dependency_environment
profile=dev
[[ "$mode" == release ]] && profile=release
python3 "$script_dir/sdk-package.py" finalize --platform linux \
  --mode "$mode" --profile "$profile" --repo-root "$repo_root" \
  --workspace "$work_root/workspace" \
  --build-dir "$(cat "$work_root/build-dir.txt")" --mcpp "$MCPP" \
  --package-root "$work_root/package" \
  --executable hello-window/hello_window \
  --executable example-workbench/example_workbench \
  ${tool_arg:+"$tool_arg"} ${widget_arg:+"$widget_arg"} ${content_arg:+"$content_arg"} ${offscreen_arg:+"$offscreen_arg"}
if [[ "$mode" == release ]]; then
  python3 -B "$script_dir/sdk_image_consumer.py" "$work_root/package"
fi
rm -rf -- "$final_package"
cp -R "$work_root/package" "$final_package"

if [[ "${CGPUI_SDK_KEEP_BUILD:-}" != "1" ]]; then
  rm -rf -- "$work_root"
fi

SOURCE_DATE_EPOCH=1704067200 python3 "$script_dir/create-release-artifact.py" \
  --platform linux --mode "$mode" --package-root "$final_package" \
  --package-name "$package_name" --archive-name "$package_name.tar.gz" \
  --output "$archive"
(cd "$output_root" && sha256sum "$package_name.tar.gz" >"$package_name.tar.gz.sha256")
cat "$archive.sha256"
