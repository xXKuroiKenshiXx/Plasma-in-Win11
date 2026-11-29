"""Recompute unified-diff hunk header line counts.

Several patches in patches/ were edited by hand after generation, leaving
`@@ -a,b +c,d @@` counts that no longer match the hunk body; GNU patch then
rejects them as "malformed". This rewrites b and d from the body. A hunk body
ends at the next hunk header, file header or end of file.

Usage: python tools/fix-patch-hunks.py [--check] FILE...
Exit code 1 with --check when any file would change.
"""

import re
import sys
from pathlib import Path

HUNK = re.compile(r"^@@ -(\d+)(?:,\d+)? \+(\d+)(?:,\d+)? @@(.*)$")
HUNK_COUNTS = re.compile(r"^@@ -\d+(?:,(\d+))?")
FILE_HEADER =("diff ", "--- ", "+++ ", "index ", "new file", "deleted file", "similarity", "rename ")


def fix(text: str) -> str:
    lines = text.split("\n")
    out = []
    i = 0
    while i < len(lines):
        m = HUNK.match(lines[i])
        if not m:
            out.append(lines[i])
            i += 1
            continue
        body = []
        j = i + 1
        while j < len(lines) and not HUNK.match(lines[j]) and not lines[j].startswith(FILE_HEADER):
            body.append(lines[j])
            j += 1
        # Trailing empty strings are either separators/the final newline or
        # blank context lines that lost their leading space. Keep as many as
        # the original header's old-count asks for.
        trailing = 0
        while body and body[-1] == "":
            body.pop()
            trailing += 1
        # an empty line inside the body is a blank context line
        body = [" " if l == "" else l for l in body]
        old = sum(1 for l in body if l[:1] in (" ", "-"))
        declared = HUNK_COUNTS.match(lines[i])
        declared_old = int(declared.group(1)) if declared and declared.group(1) else old
        extra = max(0, min(trailing, declared_old - old))
        body += [" "] * extra
        old += extra
        new = sum(1 for l in body if l[:1] in (" ", "+"))
        out.append(f"@@ -{m.group(1)},{old} +{m.group(2)},{new} @@{m.group(3)}")
        out.extend(body)
        i = j
    result = "\n".join(out)
    if not result.endswith("\n"):
        result += "\n"
    return result


def main(argv):
    check = "--check" in argv
    files = [a for a in argv if a != "--check"]
    changed = []
    for f in files:
        p = Path(f)
        before = p.read_bytes().decode("utf-8")
        after = fix(before.replace("\r\n", "\n"))
        if after != before:
            changed.append(f)
            if not check:
                p.write_bytes(after.encode("utf-8"))
    for f in changed:
        print(("would fix " if check else "fixed ") + f)
    return 1 if (check and changed) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
