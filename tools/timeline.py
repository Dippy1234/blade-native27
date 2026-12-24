"""When WindowServer's main thread draws and what it does in between, from build/ws-timeline.txt.   python3 -I tools/timeline.py [FILE]"""
import re, sys, collections
rows = []; cur = False
for l in open(sys.argv[1] if len(sys.argv) > 1 else 'build/ws-timeline.txt', errors='replace'):
    if re.match(r'  Thread 0x', l):
        if rows: break
        cur = 'ws_main' in l; continue
    m = re.match(r'( +\*?)(\d+) +(.*?) (\d+)(?:-(\d+))?$', l.rstrip()) if cur else None
    if m: rows.append((len(m[1]), int(m[4]), int(m[5] or m[4]), m[3]))
draw = [(a, b) for _, a, b, w in rows if 'render_update' in w]
join = []
for a, b in draw:
    if join and a - join[-1][1] <= 3: join[-1][1] = b
    else: join.append([a, b])
gap = [y[0] - x[0] for x, y in zip(join, join[1:])]
print(len(join), 'pictures in', rows[0][2], 'ms; start to start:', sorted(collections.Counter(gap).items()))
size = sorted(b - a + 1 for a, b in join); print('drawing takes: middle', size[len(size)//2], 'ms, longest', size[-1])
spans = [(a, b) for _, a, b, w in rows if 'run_timer_pass' in w]
short = [(a, b) for a, b in spans if not any(x <= b + 1 and y >= a - 1 for x, y in join)]
print(len(spans), 'timer runs,', len(short), 'without drawing; ms after the last drawing began:', sorted(collections.Counter(min((a - x for x, _ in join if x <= a), default=-1) for a, _ in short).items()))
deep = collections.Counter()
for a, b in short:
    path = [(d, w) for d, x, y, w in rows if x <= a <= y]
    deep[' > '.join(re.sub(r' \+ \d+ \(.*', '', w)[:60] for _, w in path if '__kernel__' not in w)[-330:]] += 1
for k, v in deep.most_common(8): print(v, k)
