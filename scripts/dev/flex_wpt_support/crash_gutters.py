"""Forced classic-scrollbar triggers; HTML EOF closes unclosed divs."""
from .crash_source import CrashSource, styles


class GutterSource(CrashSource):
    def close(self):
        super().close()
        if self.scripts or self.css or self.section:
            raise ValueError("unsupported gutter document")
        while self.stack:
            self.handle_endtag("div")

    def __init__(self, path):
        super().__init__(path)
        styles(self)
        root, = self.roots
        child, = root["children"]
        if root["style"] != {"display": "flex"} or child["children"] or root["text"].strip():
            raise ValueError("expected one scroll host")
        decl = child["style"]
        if decl == {"display": "flex", "height": "0", "overflow-x": "scroll"} and child["text"].strip():
            decl.pop("overflow-x")
            child["host"] = ["@gutter-x"]
        elif decl == {"max-width": "0px", "overflow": "scroll"} and not child["text"].strip():
            decl.pop("overflow")
            child["host"] = ["@gutter-both"]
        else:
            raise ValueError("missing forced gutter at zero size")
