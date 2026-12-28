"""Read the static literal subset used by Grid WPT helpers. Never execute JS."""

import re
from typing import NamedTuple


_NUMBER = re.compile(r"[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?")
_IDENTIFIER = re.compile(r"[a-zA-Z_$][\w$]*")
_TOKEN = re.compile(
    r"""(?P<skip>\s+|//[^\n]*|/\*.*?\*/)|"""
    r"""'(?:[^'\\]|\\.)*'|"(?:[^"\\]|\\.)*"|\x60(?:[^\x60\\]|\\.)*\x60|"""
    + _IDENTIFIER.pattern + "|" + _NUMBER.pattern + "|.", re.S)
_ESCAPE = re.compile(r"""\\(u[\da-fA-F]{4}|x[\da-fA-F]{2}|.)""", re.S)
_SPECIAL = {"t": "\t", "n": "\n", "r": "\r", "f": "\f", "b": "\b", "v": "\v",
            "\\": "\\", "'": "'", '"': '"', "\n": ""}
_HELPER = re.compile(r"test(?:_\w+|[A-Z]\w*)|grid_template_(?:columns|rows)")
_DIRECTIONS = {"gridChildHelperCol": "grid-column", "gridChildHelperRow": "grid-row"}


class Call(NamedTuple):
    line: int
    name: str
    args: list
    error: str = ""


def unquote(token):
    def decode(match):
        char = match[1]
        if char in _SPECIAL:
            return _SPECIAL[char]
        if len(char) > 1:
            return chr(int(char[1:], 16))
        raise ValueError(f"unsupported JavaScript escape: {match[0]}")

    if len(token) < 2 or token[0] not in "'\"" or token[-1] != token[0]:
        raise ValueError("expected a string literal")
    return _ESCAPE.sub(decode, token[1:-1])


class Literals:
    def __init__(self, source, line):
        self.tokens, self.lines = [], []
        for match in _TOKEN.finditer(source):
            if not match.lastgroup:
                self.tokens.append(match[0])
                self.lines.append(line)
            line += match[0].count("\n")
        self.pos = 0

    def take(self, token):
        if self.pos >= len(self.tokens) or self.tokens[self.pos] != token:
            return False
        self.pos += 1
        return True

    def pop(self):
        if self.pos >= len(self.tokens):
            raise ValueError("unexpected end of helper arguments")
        self.pos += 1
        return self.tokens[self.pos - 1]

    def sequence(self, end, depth=0):
        if depth > 8:
            raise ValueError("literal nesting limit exceeded")
        result = {} if end == "}" else []
        while not self.take(end):
            if end == "}":
                token = self.pop()
                key = token if _IDENTIFIER.fullmatch(token) else unquote(token)
                if not self.take(":") or key in result:
                    raise ValueError("invalid or duplicate object key")
                result[key] = self.value(depth)
            else:
                result.append(self.value(depth))
            if self.take(end):
                break
            if not self.take(","):
                raise ValueError("non-literal helper argument")
        return result

    def value(self, depth):
        if self.take("["):
            return self.sequence("]", depth + 1)
        if self.take("{"):
            return self.sequence("}", depth + 1)
        token = self.pop()
        if _NUMBER.fullmatch(token):
            return int(token) if token.isdecimal() else float(token)
        parts = [unquote(token)]
        while self.take("+"):
            parts.append(unquote(self.pop()))
        return "".join(parts)

    def child_helper(self, styles):
        direction = _DIRECTIONS.get(self.pop())
        if not direction or not self.take(","):
            raise ValueError("unknown GridChildHelper axis")
        key = self.pop()
        style = styles[key] if key in styles else unquote(key)
        if not self.take(")"):
            raise ValueError("dynamic GridChildHelper style")
        return direction, style

    def calls(self):
        styles, helpers = {}, {}
        blocks = []
        for i, name in enumerate(self.tokens):
            if name == "{":
                # The two legacy fixtures place all static helper calls
                # after document.fonts.ready. Reject arbitrary JS blocks.
                prefix = "".join(self.tokens[max(0, i - 12):i])
                blocks.append(prefix.endswith("document.fonts.ready.then(()=>"))
            elif name == "}" and blocks:
                blocks.pop()
            if i and self.tokens[i - 1] == "function":
                continue
            self.pos = i + 1
            line = self.lines[i]
            if all(blocks) and (name == "test" or name.startswith("assert_")) and self.take("("):
                # A top-level custom test with direct assertions. Preserve
                # it even if the file also contains recognized helper calls.
                yield Call(line, "inline", [])
                continue
            if i and self.tokens[i - 1] in ("let", "const", "var") and self.take("="):
                if self.take("new") and self.take("GridChildHelper") and self.take("("):
                    try:
                        helpers[name] = self.child_helper(styles)
                    except ValueError as err:
                        yield Call(line, name, [], str(err))
                elif self.pos + 1 < len(self.tokens) and self.tokens[self.pos + 1] == ";":
                    token = self.tokens[self.pos]
                    if token.startswith(("'", '"')):
                        try:
                            styles[name] = unquote(token)
                        except ValueError as err:
                            yield Call(line, name, [], str(err))
                continue
            if not (name == "runTest" or _HELPER.fullmatch(name)) or not self.take("("):
                continue
            try:
                if not all(blocks):
                    raise ValueError("helper call in dynamic JS block")
                args = self.sequence(")")
                if name == "runTest":
                    if i < 2 or self.tokens[i - 1] != "." or self.tokens[i - 2] not in helpers:
                        raise ValueError("unknown GridChildHelper instance")
                    args = [*helpers[self.tokens[i - 2]], *args]
                yield Call(line, name, args)
            except ValueError as err:
                yield Call(line, name, [], str(err))
