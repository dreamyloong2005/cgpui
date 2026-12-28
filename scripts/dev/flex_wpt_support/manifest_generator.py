"""Run WPT's own v9 generator, never importing anything from the checkout."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

# Pinned with tools/manifest tree 437411b68f22ab00ff42359d941235123a5b0360.
# Include the XML DTD for XHTML, as well as WPT's vendored html5lib.
GENERATOR = "784fd70b9b8ad88d99565c5aa3226ed2fd6a6b08b4dfc64864b52f468f4b2950"
PACKAGES = ("html5lib", "six", "webencodings", "atomicwrites")


def tool_files(root):
    from . import corpus

    entries = corpus.files(root, "tools/gitignore", "tools/manifest", "tools/metadata",
                           "tools/third_party/atomicwrites/atomicwrites",
                           "tools/third_party/html5lib/html5lib", "tools/third_party/six/six.py",
                           "tools/third_party/webencodings/webencodings")
    return {name: blob for name, blob in entries.items()
            if "/tests/" not in name and name.endswith((".py", ".dtd"))}


def generate(root):
    from . import corpus

    # Hash *before* copying, and import only the exact checked bytes. Untracked
    # files, stale .pyc and user site-packages cannot shadow the generator.
    tools = corpus.checked_bytes(root, tool_files(root), GENERATOR)
    corpus.CACHE.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=corpus.CACHE) as tmp:
        work = Path(tmp)
        for name, data in tools.items():
            path = work / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        names = sorted(corpus.files(root, corpus.FLEX))
        run = subprocess.run([sys.executable, "-I", "-S", "-B", Path(__file__).resolve(), root],
                             cwd=work, input=json.dumps(names).encode(), check=True,
                             stdout=subprocess.PIPE)
        return json.loads(run.stdout)


def _run():
    directory = Path.cwd() / "tools"
    sys.path.extend([str(directory), *(str(directory / "third_party" / p) for p in PACKAGES)])
    from manifest.manifest import CURRENT_VERSION, Manifest

    if CURRENT_VERSION != 9:
        raise ValueError("expected WPT manifest v9")
    result = Manifest(sys.argv[1])
    names = json.load(sys.stdin)
    result.update(((str(Path(name)), None, True) for name in names), parallel=False)
    json.dump(result.to_json(), sys.stdout, sort_keys=True)


if __name__ == "__main__":
    _run()
