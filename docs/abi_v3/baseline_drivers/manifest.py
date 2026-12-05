"""usage: manifest.py <dirA> <dirB> <outdir> <manifest.md>: byte-compare A/B, copy A to outdir, write the manifest."""
import filecmp, hashlib, os, re, shutil, sys
a, b, out, man = sys.argv[1:5]
num = re.compile(r'^[-+]?(\d+\.?\d*([eE][-+]?\d+)?|inf|nan|\.\d+([eE][-+]?\d+)?)$', re.I)
os.makedirs(out, exist_ok=True)
rows = []; bad = []
for f in sorted(os.listdir(a)):
    if f.endswith((".stderr", ".stdout")): continue
    pa, pb = os.path.join(a, f), os.path.join(b, f)
    same = os.path.exists(pb) and filecmp.cmp(pa, pb, shallow=False)
    data = open(pa, "rb").read()
    lines = data.count(b"\n")
    nv = 0
    for tok in data.decode().split():
        if num.match(tok.rstrip(",")): nv += 1
    sha = hashlib.sha256(data).hexdigest()
    shutil.copy(pa, os.path.join(out, f))
    rows.append((f, lines, nv, len(data), sha, "identical" if same else "DIFFERS"))
    if not same: bad.append(f)
with open(man, "w") as m:
    m.write("| file | lines | numeric values | bytes | sha256 | A/A (run A vs run B) |\n|---|---|---|---|---|---|\n")
    for r in rows: m.write("| %s | %d | %d | %d | %s | %s |\n" % r)
print("files", len(rows), "differing", bad)
