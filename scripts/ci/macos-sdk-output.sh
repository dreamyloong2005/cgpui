# Shared output selection for staging and archiving. Never treat a flag as a
# destination: the package script replaces the selected directory.
cgpui_sdk_output() {
  local repo="$1" cpu="$2" path flag
  shift 2
  path="build/phase-j-release/macos-$cpu"
  if [[ $# -gt 0 && "${1:-}" != -* ]]; then
    path="$1"
    shift
  fi
  tool_arg=""
  widget_arg=""
  content_arg=""
  for flag in "$@"; do
    if [[ "$flag" == --with-tools && -z "$tool_arg" ]]; then
      tool_arg=$flag
    elif [[ "$flag" == --with-widgets && -z "$widget_arg" ]]; then
      widget_arg=$flag
    elif [[ "$flag" == --with-content && -z "$content_arg" ]]; then
      content_arg=$flag
    else
      echo "expected [output-dir] [--with-tools] [--with-widgets] [--with-content] without duplicates" >&2
      return 2
    fi
  done
  variant="${tool_arg:+-tools}${widget_arg:+-widgets}${content_arg:+-content}"
  output_root=$(python3 - "$repo" "$path" "$variant" <<'PY'
from pathlib import Path
import sys

repo = Path(sys.argv[1])
root = repo / "build"
path = repo / sys.argv[2]
if ".." in path.parts or not path.is_relative_to(root) or path == root or "\n" in str(path):
    raise SystemExit("SDK output must be a subdirectory of build/")
path = path.with_name(path.name + sys.argv[3])
if any(p.is_symlink() or (p.exists() and not p.is_dir())
       for p in (path, *path.parents) if p.is_relative_to(root)):
    raise SystemExit("SDK output cannot traverse a symlink or a file")
print(path)
PY
  ) || return 2
}
