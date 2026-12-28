"""Read margin diagrams, table controls and the two used-value log checks."""
import re

from .flows_source import Panel, cascade
from .reference_source import Diagram


class MarginSheet(Panel):
    def __init__(self, path, url):
        self.notes = []
        self.anchor = False
        super().__init__(path, url)
        if self.anchor or self.headings or not self.ahem:
            raise ValueError("unexpected prose or missing Ahem")

    def handle_starttag(self, tag, attrs):
        if self.section == "p":
            if tag == "a" and not self.anchor and dict(attrs).keys() == {"href"}:
                self.anchor = True
                self.notes[-1]["href"] = dict(attrs)["href"]
                return
            if tag == "br" and not self.anchor and not attrs:
                self.notes[-1]["text"] += "\n"
                return
            raise ValueError("unmodeled margin caption")
        if tag == "p" and not self.stack and not self.section:
            if dict(attrs).keys() - {"id"}:
                raise ValueError("unexpected paragraph")
            self.section = tag
            self.notes.append(dict(position=len(self.roots), text="", **dict(attrs)))
            return
        if tag in ("table", "tr", "td"):
            Diagram.handle_starttag(self, "div", attrs)
            self.stack[-1]["tag"] = tag
            return
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "a" and self.anchor and self.section == "p":
            self.anchor = False
            return
        if tag in ("table", "tr", "td") and self.stack and self.stack[-1]["tag"] == tag:
            return Diagram.handle_endtag(self, "div")
        super().handle_endtag(tag)

    def handle_data(self, data):
        if self.section == "p":
            self.notes[-1]["text"] += data
            return
        super().handle_data(data)

    def resolve(self, em):
        def convert(nodes):
            for node in nodes:
                attrs = node["attrs"]
                if "style" in attrs:
                    attrs["style"] = re.sub(r"(\d+)em\b", lambda m: f"{int(m[1])*em}px", attrs["style"])
                convert(node["children"])
        convert(self.roots)
        cascade(self, em)


_CHECK = re.compile(
    r"""\s*var\s+(\w+)\s*=\s*getComputedStyle\(document\.getElementById\('(\w+)'\)\);"""
    r"""\s*document\.getElementById\("(\w+)"\)\.innerHTML\s*\+=\s*"<br>([^"]+)"\s*\+"""
    r"""\s*\(\(parseInt\(\1\.marginTop\)\s*&&\s*parseInt\(\1\.marginRight\)\s*&&"""
    r"""\s*parseInt\(\1\.marginBottom\)\s*&&\s*parseInt\(\1\.marginLeft\)\)"""
    r"""\s*\?\s*"([^"]+)"\s*:\s*"([^"]+)"\);\s*""")


def log(test, ref, subjects):
    if (test.notes[:-1] != ref.notes[:-1] or ref.scripts or
            test.notes[-1]["position"] != ref.notes[-1]["position"] or len(test.notes) != 4):
        raise ValueError("different instructions")
    initial, *lines = ref.notes[-1]["text"].splitlines()
    if initial != test.notes[-1]["text"] or len(lines) != len(subjects):
        raise ValueError("different log")
    script, = test.scripts
    result = []
    for label in subjects:
        match = _CHECK.match(script)
        if (not match or match[2] != label["attrs"]["id"] or match[3] != test.notes[-1]["id"]
                or match[5] == match[6]):
            raise ValueError("unmodeled used-margin check")
        result.append(dict(prefix=match[4], yes=match[5], no=match[6]))
        script = script[match.end():]
    if script.strip():
        raise ValueError("extra margin script")
    return result, lines
