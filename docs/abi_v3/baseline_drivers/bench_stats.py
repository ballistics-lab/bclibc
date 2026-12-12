import glob, json, os, re, statistics as st, sys
O = sys.argv[1]
def stats(v):
    m = st.median(v); return min(v), m, (max(v) - min(v)) / m * 100.0
def table(title, data, fmt="%.4f"):
    out = [f"### {title}", "", "| quantity | runs A / B | min | median | spread (max-min)/median % | median A | median B | A/A median diff % |", "|---|---|---|---|---|---|---|---|"]
    for q in sorted(data):
        a, b = data[q]["A"], data[q]["B"]; allv = a + b
        mn, md, sp = stats(allv); ma, mb = st.median(a), st.median(b)
        out.append(f"| {q} | {len(a)}/{len(b)} | {fmt % mn} | {fmt % md} | {sp:.2f} | {fmt % ma} | {fmt % mb} | {abs(ma-mb)/md*100:.2f} |")
    return "\n".join(out) + "\n"
# C
c = {}
for f in glob.glob(O + "/c_[AB]_*.txt"):
    s = os.path.basename(f)[2]
    for line in open(f):
        m = re.match(r"(\w+) (.+) ([\d.]+) ms", line.strip())
        if m: c.setdefault(f"{m.group(1)} {m.group(2)}", {"A": [], "B": []})[s].append(float(m.group(3)))
print(table("C core driver (bench2; per-run value = min over 25 / 9 internal repeats), ms", c))
for kind, title in (("req", "py benchmark.py, -w 50 -r 300"), ("gate", "py benchmark.py, -w 200 -r 2000 (the G-bench setting)")):
    for fld in ("mean_ms", "min_ms"):
        d = {}
        for f in glob.glob(f"{O}/{kind}_[AB]_*.json"):
            s = os.path.basename(f).split("_")[1]
            for r in json.load(open(f)): d.setdefault(f"{r['case']} {r['engine']}", {"A": [], "B": []})[s].append(r[fld])
        print(table(f"{title}: per-run {fld} (ms)", d))
