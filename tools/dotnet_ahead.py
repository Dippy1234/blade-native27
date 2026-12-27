#!/usr/bin/env python3
"""Compiles an app's .NET files (IL only) to ready ARM code once, with Microsoft's crossgen2, into a folder of our own. The app is only read.
dotnet_ahead.py APP OUT CROSSGEN2 [JOBS]"""
import concurrent.futures as cf, os, shutil, struct, subprocess, sys, tempfile, time
def kind(p):
    """'il', 'ready' or None (not a .NET file)"""
    try:
        with open(p, 'rb') as f: b = f.read()
        if b[:2] != b'MZ': return None
        e = struct.unpack_from('<I', b, 0x3c)[0]
        if b[e:e + 4] != b'PE\0\0': return None
        n, o = struct.unpack_from('<H', b, e + 6)[0], e + 24
        d = o + (112 if struct.unpack_from('<H', b, o)[0] == 0x20b else 96) + 14 * 8
        r = struct.unpack_from('<I', b, d)[0]; s = o + struct.unpack_from('<H', b, e + 20)[0]
        for i in range(n):
            vs, va, rs, ro = struct.unpack_from('<IIII', b, s + 40 * i + 8)
            if r and va <= r < va + max(vs, rs): return 'ready' if struct.unpack_from('<II', b, r - va + ro + 64)[1] else 'il'
    except (OSError, struct.error): pass
    return None
def main():
    app, out, cg = (os.path.realpath(x) for x in sys.argv[1:4]); jobs = int(sys.argv[4]) if len(sys.argv) > 4 else 6
    il, refs = [], {}
    for d, _, fs in os.walk(app):
        for f in fs:
            p = os.path.join(d, f)
            if not f.lower().endswith(('.dll', '.rhp', '.gha', '.exe')): continue
            k = kind(p)
            if not k: continue
            if f.endswith('.dll'): refs.setdefault(d, []).append(p)
            if k == 'il' and not f.endswith('.resources.dll'): il.append(p)
    fw = [d for d in refs if '/shared/Microsoft.NETCore.App/' in d]
    base = [d for d in refs if os.path.basename(d) == 'Resources']
    def one(p):
        o = os.path.join(out, p[1:]); t = time.time()
        if os.path.exists(o) and int(os.path.getmtime(o)) == int(os.path.getmtime(p)): return p, 0, 'there', 0
        os.makedirs(os.path.dirname(o), exist_ok=True); seen, r = set(), []
        for d in fw + [os.path.dirname(p)] + base + sorted(refs):               # the first file of a name counts
            for x in refs.get(d, []):
                n = os.path.basename(x).lower()
                if n not in seen: seen.add(n); r.append(x)
        box = tempfile.mkdtemp(); q = p
        if not p.lower().endswith(('.dll', '.exe')):                           # crossgen2 takes no other names; the name is not in the file
            q = os.path.join(box, os.path.splitext(os.path.basename(p))[0] + '.dll'); shutil.copyfile(p, q)
        with open(os.path.join(box, 'x.rsp'), 'w') as f:
            f.write('\n'.join([q, '-o:' + o + '.new', '--targetos:osx', '--targetarch:arm64', '-O'] + ['-r:' + x for x in r]))
        s = subprocess.run([cg, '@' + f.name], capture_output=True, text=True, stdin=subprocess.DEVNULL); shutil.rmtree(box)
        if s.returncode == 0 and kind(o + '.new') == 'ready': m = os.stat(p); os.utime(o + '.new', ns=(m.st_mtime_ns, m.st_mtime_ns)); os.chmod(o + '.new', 0o644); os.rename(o + '.new', o); return p, 1, '', time.time() - t
        if os.path.exists(o + '.new'): os.unlink(o + '.new')
        return p, -1, (s.stdout + s.stderr).strip()[-300:], time.time() - t
    il.sort(key=lambda p: -os.path.getsize(p)); done = bad = 0
    with cf.ThreadPoolExecutor(jobs) as ex:
        for p, r, why, s in ex.map(one, il):
            if r < 0: bad += 1; print('NOT:', os.path.relpath(p, app)[-90:], '|', why.replace('\n', ' ')[-200:], flush=True)
            else: done += 1
    print(f'{done} files ready, {bad} not possible, of {len(il)}')
main()
