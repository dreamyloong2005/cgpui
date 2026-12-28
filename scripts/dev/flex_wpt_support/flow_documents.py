"""Inert local-reference documents for root, iframe and column items."""
import re

from grid_wpt_support import cascade
from . import flow_columns_item, flow_iframe_item, flow_root_node
from . import flow_quirks_body, flow_button_percent, flow_inline_document
from .square_source import Source

_PREFIX = "/css/css-flexbox/"
_ADAPTERS = {"flexbox-iframe-intrinsic-size-001": flow_iframe_item,
             "flexbox-baseline-nested-001": flow_inline_document,
             "dynamic-isize-change-001": flow_inline_document,
             "flexbox_quirks_body": flow_quirks_body,
             "percentage-descendant-of-anonymous-flex-item": flow_button_percent,
             "flexbox-root-node-001a": flow_root_node, "flexbox-root-node-001b": flow_root_node,
             "flexbox_columns-flexitems": flow_columns_item, "flexbox_columns-flexitems-2": flow_columns_item}


class Document(Source):
    tags = Source.tags | {"iframe"}

    def __init__(self, path, links):
        self.content = []
        self.ahem = False
        super().__init__(path, path.parent)
        if (self.refs != links or self.executable or self.stack or self.special or not self.doctype or
                any(n["attrs"].keys() - {"style"} for n in self.nodes)):
            raise ValueError("unexpected scripts, reference or document tree")
        css, = self.css
        if re.search(r"@|\\|url\(|::|:before|:after|(?:^|[;{])\s*content\s*:", css, re.I):
            raise ValueError("external or generated CSS")

    def sheet(self, href):
        if href != "/fonts/ahem.css":
            raise ValueError("unsupported stylesheet")
        self.ahem = True

    def handle_starttag(self, tag, attrs):
        if len(dict(attrs)) != len(attrs) or tag == "iframe" and dict(attrs).keys() != {"style"}:
            raise ValueError("unexpected attributes or iframe source")
        super().handle_starttag(tag, attrs)

    def handle_data(self, data):
        if not self.stack and not self.special and data.strip():
            self.content.append(data.strip())
        super().handle_data(data)

    def fixture(self):
        if self.content or self.document_attrs or not self.nodes:
            raise ValueError("unexpected body or document text")
        return dict(css=self.css[0], nodes=self.nodes, selector="*", check_wrapper=True)


def collect(path, row, browser):
    adapter = _ADAPTERS.get(path.stem)
    if not adapter or row["urls"] != [_PREFIX + path.name]:
        return []
    try:
        base = path.stem[:-1] if adapter is flow_root_node else path.stem
        ref = base + "-ref.html"
        if adapter in (flow_quirks_body, flow_button_percent):
            ref = "reference/" + ref
        if (row["references"] != [[_PREFIX + ref, "=="]] or any(v["metadata"] for v in row["variants"])):
            raise ValueError("unexpected reference or metadata")
        if hasattr(adapter, "read"):
            data = adapter.read(path, row["references"], path.parent / ref, browser)
        else:
            subject, target = Document(path, row["references"]), Document(path.parent / ref, [])
            if adapter is flow_root_node:
                data = adapter.build(subject, target, browser)
            else:
                panels = [subject.fixture(), target.fixture()]
                data = adapter.build(subject, target, *cascade.computed_styles(panels, browser))
        data.setdefault("comparison", "document-item")
        return [dict(kind="flows", name=path.name, reference=_PREFIX + ref, **data)]
    except (ValueError, TypeError, KeyError, IndexError, OSError) as exc:
        return [dict(kind="unsupported", name=path.name, reason=f"document item: {exc}")]


def compare(case, results):
    return _ADAPTERS[case["name"].removesuffix(".html")].compare(case, results)
