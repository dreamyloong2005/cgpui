"""Legacy inline contents in nested column boxes, followed by img.alt reflection."""
import re

from .crash_document import Document, program


class Pre(Document):
    def __init__(self, path):
        self.runs = ["", ""]
        super().__init__(path)

    def handle_data(self, data):
        if self.stack == ["pre"] and not self.section:
            if len(self.tags) > 2:
                raise ValueError("unexpected preformatted child")
            self.runs[len(self.tags)-1] += data
        else:
            super().handle_data(data)


def collect(path, name):
    doc = Pre(path)
    if (doc.tags != [("pre", {"id": "a"}, ()), ("img", {"id": "b"}, ("pre",))] or doc.text or
            doc.stack != ["pre"]):
        raise ValueError("expected only a source-less image and preformatted text")
    before, after = doc.runs
    # HTML removes one LF immediately following the pre start tag.
    before = before.removeprefix("\n")
    if not re.fullmatch(r"\n +", before) or after != "\n":
        raise ValueError("missing preserved preformatted line break")
    rules = doc.rules()
    if rules.keys() != {"#a", "*"} or rules["#a"] != {"display": "-webkit-box"}:
        raise ValueError("expected a legacy box")
    if rules["*"] != {"columns": "0", "height": "1vh"}:
        raise ValueError("expected zero column width and a viewport-relative fragmentainer")
    if not re.fullmatch(r'window\.addEventListener\("DOMContentLoaded",\s*\(\)\s*=>\s*\{\s*'
                        r'b\.alt\s*=\s*""\s*;?\s*\}\s*\)\s*;?', doc.script()):
        raise ValueError("missing reflected alt addition")
    fields = [800, 600, "@fragment", "display:" + rules["#a"]["display"], rules["*"]["columns"],
              rules["*"]["height"], "pre", before.encode().hex(), "img", "no-source", "no-alt",
              after.encode().hex(), "DOMContentLoaded", "add-alt", "-"]
    case = program(name, fields, ["legacy", "fragmented", "remove-image", "retain-wrapper", "reconstruct", "reflow"])
    case["comparison"] = "native-fragmented-image-events"
    return case


def compare(case, responses):
    if len(responses) == 1 and len(case["expected"]) == 1:
        events, _, counts = responses[0].partition("|")
        if events == case["expected"][0] and re.fullmatch(r"\d+ \d+ \d+ \d+", counts):
            first, old, second, new = map(int, counts.split())
            if 0 < old < first and 0 < new < second:
                return dict(status="passed", actual=responses, fragment_counts=[first, second],
                            image_continuations=[old, new])
    return dict(status="failed", actual=responses)
