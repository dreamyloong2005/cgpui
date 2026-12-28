"""Compare shuffled flex items and ordinary inline spans with a literal control line."""
import re

from .geometry_text import text_fields
from .generated_text_panels import phrases
from .flows_source import Panel
from .reference_run_source import Runs
from .reference_source import local_pair


class Phrases(Runs):
    def __init__(self, path, url):
        self.breaks = []
        Panel.__init__(self, path, url)
        if self.scripts or self.headings:
            raise ValueError("unexpected heading or script")

    def handle_starttag(self, tag, attrs):
        if tag == "p" and self.section is None and not self.stack:
            if self.roots or attrs:
                raise ValueError("unexpected paragraph")
            self.section = "p" if not self.caption else "second"
            return
        super().handle_starttag(tag, attrs)

    def handle_endtag(self, tag):
        if tag == "p" and self.section == "second":
            self.section = None
            return
        super().handle_endtag(tag)

    def handle_data(self, data):
        if self.section == "second" or not self.section and not self.stack and data.strip():
            self.roots.append(dict(tag="phrase", children=[], attrs={}, text=data))
        elif self.stack and self.stack[-1]["attrs"] == {"style": "display:inline-block"}:
            self.stack[-1]["text"] = data
        else:
            super().handle_data(data)


def _word(value, family, em):
    return text_fields(dict(default_family=family, text=value, anonymous_run=True),
                       {"font-size": f"{em}px"})


def build(path, row, ref, family, em):
    location = "reference" if ref.startswith("/css/css-flexbox/reference/") else None
    test, target = local_pair(path, row, ref, Phrases, folder=location)
    if test.caption != target.caption or test.breaks or target.breaks or target.styles:
        raise ValueError("different text document")
    test.resolve(em)
    panel, = test.roots
    display = panel["style"].get("display")
    if display not in ("block", "flex") or panel["style"].keys() != {"display"}:
        raise ValueError("invalid phrase display")
    flex = display == "flex"
    block = dict(width=test.available, children=[])
    box = block if flex else dict(width=test.available, children=[block])
    words = []
    for i, n in enumerate(panel["children"]):
        if n["style"].keys() - {"order"} or n["tag"] not in (("anonymous", "div") if flex else ("span",)):
            raise ValueError("nested or styled words")
        if not flex and i and i in panel.get("gaps", {}):
            words.append(" ")
            block["children"].append(dict(inline_block=True, **_word(" ", family, em)))
        words.append(n["text"])
        child = _word(n["text"], family, em)
        if n["tag"] == "anonymous":
            child["text_anonymous"] = True
        elif not flex:
            child["inline_block"] = True
        child["style"] = ";".join(f"{k}:{v}" for k, v in n["style"].items())
        block["children"].append(child)
    if flex:
        left, mid, right = target.roots
        if (left["tag"] != right["tag"] or left["tag"] != "phrase" or mid["children"] or
                mid["attrs"] != {"style": "display:inline-block"} or left["text"][-1].isspace() or
                right["text"][0].isspace()):
            raise ValueError("expected adjoining unspaced phrases")
        order = [n["text"].strip() for n in target.roots]
    else:
        paragraph, = target.roots
        if paragraph["tag"] != "phrase":
            raise ValueError("expected a plain reference paragraph")
        order = re.split(r"( )", " ".join(paragraph["text"].split()))
    if sorted(words) != sorted(order) or len(set(order)-{" "}) != len([x for x in order if x != " "]):
        raise ValueError("missing or ambiguous phrase")
    probes = [dict(measure_text=True, **_word(word, family, em)) for word in order]
    return dict(boxes=[box, *probes], expected=[dict(side="order", words=words, target=order, flex=flex)],
                **phrases(block, words, order, flex))
