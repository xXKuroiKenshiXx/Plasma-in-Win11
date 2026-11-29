#!/usr/bin/env bash
# regen-patches.sh - canonicalize patches/ against the pinned upstream tarballs.
#
# Several patches were hand-edited (wrong hunk counts, one stored as UTF-16)
# and GNU patch - which Craft uses - rejects them. For each component this
# extracts the pinned tarball into a scratch git repo, applies every patch in
# order with `git apply --recount`, and rewrites the patch from `git diff`.
# Finally each regenerated patch is checked with GNU patch --dry-run in
# sequence, exactly as Craft applies them.
#
# Usage: craft/regen-patches.sh [--check] [component...]
#   --check  verify only, do not rewrite patches/
# Needs: curl, tar, git, patch (Craft's dev-utils patch.exe works).
set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
CHECK=0
if [[ "${1:-}" == "--check" ]]; then CHECK=1; shift; fi
SCRATCH="$(mktemp -d)"
trap 'rm -rf "$SCRATCH"' EXIT
PATCH_BIN="${PATCH_BIN:-patch}"
G=(git -c core.autocrlf=false -c core.safecrlf=false -c user.email=regen@localhost -c user.name=regen)

components() {
    python -I -c "import json,sys;d=json.load(open(sys.argv[1]))['components'];[print(k,v['version']) for k,v in d.items() if k!='qtbase']" \
        "$REPO/upstream-versions.json" | tr -d '\r'
}

url_for() {
    local c=$1 v=$2 minor=${2#*.}; minor=${minor%%.*}
    if (( minor >= 10 )); then
        echo "https://download.kde.org/stable/frameworks/${v%.*}/$c-$v.tar.xz"
    else
        echo "https://download.kde.org/stable/plasma/$v/$c-$v.tar.xz"
    fi
}

extract() {
    local c=$1 v=$2 dir="$SCRATCH/$1"
    rm -rf "$dir"; mkdir -p "$dir"
    [[ -f "$SCRATCH/$c.tar.xz" ]] || curl -sfL -o "$SCRATCH/$c.tar.xz" "$(url_for "$c" "$v")"
    # symlink failures on Windows are harmless for patching
    tar xf "$SCRATCH/$c.tar.xz" -C "$dir" --strip-components=1 2>/dev/null || true
    echo "$dir"
}

fail=0
while read -r c v; do
    if (( $# > 0 )) && [[ ! " $* " == *" $c "* ]]; then continue; fi
    mapfile -t patches < <(ls "$REPO/patches/$c"/*.patch 2>/dev/null | sort)
    (( ${#patches[@]} )) || continue
    cfail=0
    src=$(extract "$c" "$v")
    (cd "$src" && "${G[@]}" init -q && "${G[@]}" add -A && "${G[@]}" commit -qm base)
    for p in "${patches[@]}"; do
        tmp="$SCRATCH/in.patch"
        # normalize encoding (UTF-16 -> UTF-8) and line endings before applying
        if head -c2 "$p" | od -An -tx1 | grep -q "ff fe"; then
            iconv -f UTF-16LE -t UTF-8 "$p" | sed '1s/^\xEF\xBB\xBF//' | tr -d '\r' > "$tmp"
        else
            tr -d '\r' < "$p" > "$tmp"
        fi
        # Repairs for hand edits: "a/\path" headers, blank context lines that
        # lost their leading space, and trailing blank lines at end of file.
        python -I - "$tmp" <<'PY'
import re, sys
p = sys.argv[1]
lines = open(p, encoding="utf-8").read().split("\n")
while lines and lines[-1] == "":
    lines.pop()
out, in_hunk = [], False
for l in lines:
    l = re.sub(r"^(diff --git a/|--- a/)\\", r"\1", l)
    if l.startswith("@@"):
        # "diff --git" followed directly by a hunk: restore ---/+++ headers
        if out and out[-1].startswith("diff --git "):
            m = re.match(r"diff --git a/(\S+) b/(\S+)", out[-1])
            out += [f"--- a/{m.group(1)}", f"+++ b/{m.group(2)}"]
        in_hunk = True
    elif l.startswith(("diff ", "--- ", "+++ ", "index ")):
        in_hunk = False
    elif in_hunk and l == "":
        l = " "
    out.append(l)
open(p, "w", encoding="utf-8", newline="\n").write("\n".join(out) + "\n")
PY
        if ! (cd "$src" && "${G[@]}" apply --recount --whitespace=nowarn "$tmp" 2>/dev/null); then
            # git apply has no fuzz; GNU patch (what Craft runs) does.
            python -I "$REPO/craft/fix-patch-hunks.py" "$tmp" >/dev/null
            if ! "$PATCH_BIN" -d "$src" -p1 --batch --quiet --no-backup-if-mismatch --ignore-whitespace -F3 -i "$tmp" >/dev/null 2>&1; then
                echo "FAIL apply $c/$(basename "$p")"; cfail=1; break
            fi
            find "$src" \( -name '*.orig' -o -name '*.rej' \) -delete
        fi
        (cd "$src" && "${G[@]}" add -A && "${G[@]}" diff --cached --binary > "$SCRATCH/out.patch" && "${G[@]}" commit -qm "$(basename "$p")")
        if (( CHECK )); then
            cmp -s "$SCRATCH/out.patch" "$p" || echo "would rewrite $c/$(basename "$p")"
        else
            cp "$SCRATCH/out.patch" "$p"
        fi
    done
    # verify with GNU patch in order, like Craft does
    if (( ! CHECK )); then
        src=$(extract "$c" "$v")
        for p in "${patches[@]}"; do
            "$PATCH_BIN" -d "$src" -p1 --batch --quiet -i "$p" >/dev/null 2>&1 \
                || { echo "FAIL gnu-patch $c/$(basename "$p")"; cfail=1; break; }
        done
    fi
    (( cfail )) && fail=1 || echo "ok $c"
done < <(components)
exit $fail
