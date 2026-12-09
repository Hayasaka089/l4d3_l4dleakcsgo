"""Whitespace-tolerant source assertions, preserving literal contents.

These checks inspect source wiring, not compiled behavior. Keeping the helper
here avoids making source-style choices part of the gameplay specifications.
"""
import re

_PART = re.compile(r'//[^\r\n]*|/\*.*?\*/|R"(?P<d>[^ ()\\\s]{0,16})\(.*?\)(?P=d)"|"(?:\\.|[^"\\])*"'
                   r"|'(?:\\.|[^'\\])*'|\\\r?\n|\s+|.", re.S)


def _compact(text):
    chars, offsets = [], []
    for match in _PART.finditer(text):
        value = match.group()
        if value.isspace() or value.startswith(('//', '/*', '\\\n', '\\\r\n')):
            continue
        chars.append(value)
        offsets.extend(range(match.start(), match.end()))
    return ''.join(chars), offsets


class SourceText(str):
    def __contains__(self, needle):
        return str.__contains__(self, needle) or _compact(needle)[0] in _compact(self)[0]

    def count(self, needle, *bounds):
        return _compact(str(self)[slice(*bounds)] if bounds else self)[0].count(_compact(needle)[0])

    def index(self, needle, start=0, end=None):
        try:
            return str.index(self, needle, start, len(self) if end is None else end)
        except ValueError:
            compact, offsets = _compact(str(self)[start:end])
            index = compact.index(_compact(needle)[0])
            return start + offsets[index]

    def __getitem__(self, index):
        return SourceText(str.__getitem__(self, index))

    def replace(self, *args):
        return SourceText(str.replace(self, *args))

    def split(self, separator=None, maxsplit=-1):
        if separator is None:
            return [SourceText(part) for part in str.split(self, None, maxsplit)]
        parts, remaining = [], SourceText(self)
        while maxsplit < 0 or len(parts) < maxsplit:
            try:
                at = remaining.index(separator)
            except ValueError:
                break
            # Match the whole whitespace-tolerant separator using its last
            # canonical character's original position.
            compact, offsets = _compact(remaining[at:])
            length = offsets[len(_compact(separator)[0]) - 1] + 1
            parts.append(remaining[:at])
            remaining = remaining[at + length:]
        return parts + [remaining]
