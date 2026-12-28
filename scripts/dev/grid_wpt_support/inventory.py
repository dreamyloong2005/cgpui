"""Classify all files in the pinned Grid tree independently of adapter coverage."""
from html.parser import HTMLParser
import posixpath
import re
from urllib.parse import urljoin, urlsplit


class Links(HTMLParser):
    def __init__(self, source, path):
        super().__init__()
        self.harness_script = self.spec_link = False
        self.refs = []
        self.simple_matches = True
        self.path = "/css/css-grid/" + path
        self.feed(source)
        self.close()

    def handle_starttag(self, tag, attrs):
        if tag == "script" and dict(attrs).get("src") == "/resources/testharness.js":
            self.harness_script = True
        if tag == "link":
            data = dict(attrs)
            if data.get("rel") == "help" and data.get("href"):
                self.spec_link = True
            if (data.get("rel") or "").lower() in {"match", "mismatch"} and data.get("href"):
                url = urlsplit(urljoin(self.path, data["href"]))
                if (data["rel"].lower() != "match" or url.query or url.fragment or
                        url.netloc or url.scheme or "media" in data):
                    self.simple_matches = False
                if not url.netloc:
                    self.refs.append(posixpath.relpath(url.path, "/css/css-grid"))


def inventory(grid, files):
    records = {}
    incoming = set()
    for path in files:
        entry = records[path] = {"type": "support"}
        if not path.endswith(".html"):
            continue
        source = (grid / path).read_text(encoding="utf-8-sig")
        links = Links(source, path)
        if links.harness_script:
            entry["harness_script"] = True
        if links.spec_link:
            entry["spec_link"] = True
        refs = links.refs
        if refs:
            entry["references"] = refs
            entry["single_match"] = links.simple_matches and len(refs) == 1
            incoming.update(refs)
        if "check-layout-th.js" in source:
            category = "geometry"
        elif "testharness.js" in source:
            category = "testharness"
        elif refs:
            category = "reftest"
        elif "crash" in path:
            category = "crashtest"
        elif "support" in path.split("/"):
            category = "support"
        else:
            category = "unclassified"
        entry.update(type=category, tentative=".tentative." in path,
                     level3=path.startswith("grid-lanes/") or
                     bool(re.search(r"intrinsic.*\.tentative\.html$", path) and
                          path.startswith("parsing/")))
    for path, entry in records.items():
        if entry["type"] == "unclassified" and (
                path in incoming or re.search(r"-ref(?:[.-]|[0-9])", path) or
                "reference" in path.split("/")):
            entry["type"] = "reference"
    return records
