#!/usr/bin/env python3
"""Decides whether an automatic change of the patches may go out without a human. Compares the patches now with those
of a git revision. Refuses (exit 3) when
  - a file outside `allowed` changed
  - our own lines changed in a start-up file (`locked` in boot/guard.txt): a mistake there can hang the watch
  - one of our lines went missing from a `keep` file (settings that hold size, battery, and pairing together)
  - a test (`tests`) lost a line: new tests are welcome, weaker ones are not
  - the patches no longer touch a file that they did, or lost more than 3 % of their lines: a feature may be gone
Usage: guard.py <git revision> [patch folder]"""
import fnmatch, glob, os, re, subprocess, sys

base, folder = sys.argv[1], (sys.argv[2:] or ["patches"])[0]
git = lambda *a: subprocess.run(["git", *a], capture_output=True, text=True, check=True).stdout
rules = {"allowed": [], "locked": [], "keep": [], "tests": []}
for line in open("boot/guard.txt"):
    line = line.split("#")[0].split()
    if line: rules[line[0]].append(line[1])
match = lambda path, kind: any(fnmatch.fnmatch(path, p) for p in rules[kind])

def ours(texts):
    """{file: our added and removed lines, in order}"""
    out = {}
    for text in texts:
        path = None
        for line in text.split("\n"):
            m = re.match(r"diff --git a/(\S+) b/", line)
            if m: path, body = m[1], False; out.setdefault(path, [])
            elif path and line.startswith("@@"): body = True
            elif path and body and line[:1] in "+-" and line: out[path].append(line.rstrip())
    return out

old_names = [n for n in git("ls-tree", "-r", "--name-only", base, folder).split() if n.endswith(".patch")]
old = ours(git("show", f"{base}:{n}") for n in old_names)
new = ours(open(n, errors="replace").read() for n in sorted(glob.glob(folder + "/*.patch")))
bad = []
for line in git("status", "--porcelain", "-uall").splitlines() + ["   " + n for n in git("diff", "--name-only", base, "HEAD").split()]:
    path = line[3:]
    if not match(path, "allowed"): bad.append(f"`{path}` changed: only the patches and the upstream revision may")
for path in git("ls-tree", "-r", "--name-only", base).split():
    if match(path, "tests") and not set(git("show", f"{base}:{path}").split("\n")) <= set(open(path).read().split("\n") if os.path.exists(path) else []):
        bad.append(f"test `{path}` lost lines")
for path in sorted(new): # tests inside the patches: ours stay, and no more of upstream's lines go
    if match(path, "tests"):
        for line in set(old.get(path, [])) - set(new[path]) | {l for l in set(new[path]) - set(old.get(path, [])) if l[0] == "-"}:
            if line[1:].strip(): bad.append(f"test `{path}`: lost `{line[1:].strip()}`")
for path in sorted(old):
    if path not in new: bad.append(f"`{path}` is no longer patched"); continue
    if old[path] == new[path]: continue
    if match(path, "locked"): bad.append(f"start-up file `{path}`: our lines changed")
    if match(path, "keep"):
        for line in old[path]:
            if line not in new[path] and line[1:].strip() and not line[1:].lstrip().startswith("#"): bad.append(f"`{path}`: lost `{line[1:].strip()}`")
for path in sorted(set(new) - set(old)):
    if match(path, "locked"): bad.append(f"start-up file `{path}`: newly patched")
count = lambda d: sum(map(len, d.values()))
if count(new) < 0.97 * count(old): bad.append(f"our changes shrank from {count(old)} to {count(new)} lines")
changed = [p for p in new if new[p] != old.get(p)]
print(f"Our lines changed in {len(changed)} of {len(new)} files" + (": " + ", ".join(f"`{p}`" for p in changed[:30]) if changed else "."))
if bad:
    print("\n**A human must look at this:**\n" + "\n".join("- " + b for b in dict.fromkeys(bad)))
    sys.exit(3)
print("GUARD_OK")
