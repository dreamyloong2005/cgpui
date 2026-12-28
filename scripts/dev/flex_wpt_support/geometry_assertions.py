"""Read literal testharness geometry programs without executing JavaScript."""
from grid_wpt_support.layout_phases import Stages
from grid_wpt_support.parsing_literals import unquote
from .geometry_pairs import bottom_pairs, ordering, tallest
from .geometry_programs import bound_variable, scoped_promises


class Assertions(Stages):
    def __init__(self, program, nodes):
        super().__init__([program], nodes)
        self.tests = []
        self.sweep = None
        self.offset_helper = False
        self.ids = {}

    def ref(self, name, value):
        self.by_id(name)  # Reject a missing or ambiguous test subject.
        return [name, value]

    def end_test(self):
        self.expect("}")
        if self.take(","):
            unquote(self.pop())
        self.expect(");")

    def measurement(self, name):
        self.expect(".")
        if self.take("getBoundingClientRect"):
            self.expect("().width")
            return self.ref(name, "width")
        metric = self.pop()
        if metric not in ("offsetWidth", "offsetHeight"):
            raise ValueError("unsupported CSSOM measurement")
        return self.ref(name, metric)

    def direct(self):
        ids, variables = self.ids.copy(), {}
        while self.take("var") or self.take("const"):
            name = self.pop()
            self.expect("=")
            bound_variable(self, ids, variables, name)
        while any(self.starts(k) for k in ("assert_equals", "assert_not_equals", "assert_greater_than", "assert_less_than")):
            op = self.pop()
            self.expect("(")
            if self.take("document"):
                self.expect(".getElementById(")
                subject = unquote(self.pop())
                self.expect(")")
                expr = self.measurement(subject)
            elif self.offset_helper and self.take("offsetFromItem"):
                a, b = self.args_without_semicolon()
                expr = ["-", self.ref(a, "top"), self.ref(b, "top")]
            elif self.tokens[self.pos] in ids:
                expr = self.measurement(ids[self.pop()])
            else:
                expr = variables[self.pop()]
                if self.take("+"):
                    expr = ["+", expr, variables[self.pop()]]
            self.expect(",")
            target = self.pop()
            if target == "document":
                self.expect(".getElementById(")
                subject = unquote(self.pop())
                self.expect(")")
                right = self.measurement(subject)
            elif target in ids:
                right = self.measurement(ids[target])
            else:
                right = variables[target] if target in variables else int(target)
            if self.take(","):
                unquote(self.pop())
            self.expect(");")
            self.tests.append((op, expr, right))

    def args_without_semicolon(self):
        self.expect("(")
        return self.sequence(")")

    def rounding(self):
        if self.take("assert_true"):
            self.expect("(last.getBoundingClientRect().right <= flex.getBoundingClientRect().right);")
            self.tests.append(("le", self.ref("last", "right"), self.ref("flex", "right")))
            return
        self.expect("for(let i=0;i<")
        count = int(self.pop())
        self.expect(";i++){const")
        axis = self.pop()
        if axis not in ("width", "height") or not 1 <= count <= 100:
            raise ValueError("unsupported size sweep")
        self.expect("=(")
        start = int(self.pop())
        self.expect("+i/10)+'px';")
        self.expect(f"flex.style.{axis}={axis};")
        edge = "right" if axis == "width" else "bottom"
        self.expect(f"assert_equals(last.getBoundingClientRect().{edge},"
                    f"flex.getBoundingClientRect().{edge},{axis});}}")
        self.sweep = dict(axis=axis, values=[start + i / 10 for i in range(count)])
        self.tests.append(("assert_equals", self.ref("last", edge), self.ref("flex", edge)))

    def loop(self):
        self.expect("for (const id of")
        ids = self.value(0)
        self.expect("){test(()=>{const rect=document.getElementById(id).getBoundingClientRect();")
        for axis in ("width", "height"):
            self.expect(f"assert_equals(rect.{axis},")
            number = int(self.pop())
            self.expect(",")
            unquote(self.pop())
            self.expect(");")
            self.tests.extend(("assert_equals", self.ref(name, axis), number) for name in ids)
        self.expect("},id);}")

    def read(self):
        if self.starts("promise_setup"):
            scoped_promises(self)
        elif self.starts("function tallestItem"):
            tallest(self)
        elif self.starts("var t=async_test()"):
            ordering(self)
        while self.take("var"):
            name = self.pop()
            self.expect("=document.getElementById(")
            self.ids[name] = unquote(self.pop())
            self.expect(");")
        if self.starts("function offsetFromItem"):
            self.expect("""function offsetFromItem(greenId,itemId) {
                var green=document.getElementById(greenId); var item=document.getElementById(itemId);
                return green.getBoundingClientRect().top-item.getBoundingClientRect().top; }""")
            self.offset_helper = True
        if self.starts("for"):
            self.loop()
        while self.take("test"):
            if self.starts("(function"):
                self.expect("(function(){")
            else:
                self.expect("(()=>{")
            if self.starts("for(let") or self.starts("assert_true"):
                self.rounding()
            elif self.starts("var elements = document.querySelectorAll("):
                bottom_pairs(self)
            else:
                self.direct()
            self.end_test()
        if self.pos != len(self.tokens) or not self.tests or self.sweep and len(self.tests) != 1:
            raise ValueError("untranslated testharness statements")
        return dict(comparisons=self.tests, sweep=self.sweep, block_measurements=self.offset_helper or
                    any(isinstance(a, list) and a[0] == "-" and a[1][1] == "top" for _, a, _ in self.tests))
