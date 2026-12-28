"""Read the literal CSS assignments between checkLayout layout flushes."""
from copy import deepcopy
import re

from grid_wpt_support.layout_phases import Stages, style
from grid_wpt_support.parsing_literals import unquote

_STYLE = {"alignItems", "justifyContent", "alignSelf", "position", "width", "padding", "height", "display"}


class Changes(Stages):
    def __init__(self, program, nodes):
        super().__init__([program], nodes)
        self.original, self.variables, self.flushed = nodes, {}, set()
        self.before = deepcopy(nodes)

    def _get(self):
        self.expect("document.getElementById(")
        node = self.by_id(unquote(self.pop()))
        self.expect(")")
        return [next(i for i, n in enumerate(self.nodes) if n is node)]

    def _set(self, indices):
        self.expect(".")
        if self.take("style"):
            self.expect(".")
            field = self.pop()
            if field not in _STYLE:
                raise ValueError("unsupported dynamic CSS assignment")
            self.expect("=")
            value = unquote(self.pop())
            if field == "display" and value != "none":
                raise ValueError("unsupported change in display role")
            key = re.sub(r"[A-Z]", lambda m: "-" + m[0].lower(), field)
            for i in indices:
                if "image" in self.nodes[i]:
                    raise ValueError("dynamic image styling")
                style(self.nodes[i], key, value)
        elif self.take("classList"):
            self.expect(".add(")
            item = unquote(self.pop())
            self.expect(")")
            for i in indices:
                attrs = self.nodes[i]["attrs"]
                attrs["class"] = (attrs.get("class", "") + " " + item).strip()
        elif self.take("height"):
            self.expect("=")
            size = int(self.pop())
            if len(indices) != 1 or self.nodes[indices[0]]["tag"] != "canvas" or not 0 < size <= 4096:
                raise ValueError("unsupported dynamic dimension hint")
            # Canvas content attributes change its backing dimensions, not CSS height.
            node = self.nodes[indices[0]]
            node["image"]["image_height"] = size
            node["attrs"]["height"] = str(size)
        elif self.pop() in ("offsetLeft", "offsetHeight", "offsetWidth", "offsetTop"):
            for i in indices:
                if i not in self.flushed:
                    self.before[i] = deepcopy(self.nodes[i])
                    self.flushed.add(i)
        else:
            raise ValueError("unsupported dynamic operation")
        self.expect(";")

    def read(self):
        wrapper = ""
        if self.take("function"):
            wrapper = self.pop()
            self.expect("(){")
        elif self.starts("window.onload") or self.starts("onload"):
            if self.take("window"):
                self.expect(".")
            self.expect("onload=function(){")
            wrapper = "onload="
        while not self.starts("checkLayout("):
            if self.starts("document.body."):
                self.expect("document.body.")
                if self.pop() not in ("offsetHeight", "offsetLeft", "offsetTop", "offsetWidth"):
                    raise ValueError("unsupported dynamic body assignment")
                self.expect(";")
            elif self.take("for"):
                self.expect("(const")
                name = self.pop()
                self.expect("of document.querySelectorAll(")
                selector = unquote(self.pop())
                if not re.fullmatch(r"\.[\w-]+", selector):
                    raise ValueError("unsupported dynamic selector")
                group = self.by_class(selector[1:])
                self.expect("))")
                self.expect(name)
                self._set([i for i, n in enumerate(self.nodes) if any(n is x for x in group)])
            elif self.take("requestAnimationFrame"):
                self.expect("(function(){")
                if wrapper:
                    raise ValueError("nested dynamic wrapper")
                wrapper = "raf()"
            elif self.starts("document.getElementById"):
                self._set(self._get())
            else:
                declare = self.take("let") or self.take("var") or self.take("const")
                name = self.pop()
                if not declare and name not in self.variables:
                    raise ValueError("unknown dynamic variable")
                if self.take("="):
                    self.variables[name] = self._get()
                    self.expect(";")
                elif not declare:
                    self._set(self.variables[name])
                else:
                    raise ValueError("invalid variable declaration")
        self.read_check()
        self.take(";")
        if wrapper:
            self.expect("}")
            if wrapper == "raf()":
                self.expect(")")
            elif wrapper != "onload=":
                self.expect(wrapper + "()")
            self.take(";")
        if self.pos != len(self.tokens) or not self.done or self.nodes == self.original:
            raise ValueError("incomplete checkLayout or additional dynamic assertions")
        selector, nodes = self.observations[0]
        return selector, nodes, self.before


def changed(program, nodes):
    try:
        return Changes(program, nodes).read()
    except (IndexError, KeyError, ValueError) as error:
        raise ValueError(f"unsupported dynamic checkLayout: {error}") from error
