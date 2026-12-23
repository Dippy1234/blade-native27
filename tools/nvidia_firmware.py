"""Takes the four GSP firmware files out of NVIDIA's own Linux package (private/nvidia-package, downloaded from download.nvidia.com) without running it.
Every file must match the checksum pinned in nullmoth's package/fw_fetch.sh. Result: private/nvidia-package/firmware. NVIDIA's files: never published."""
import hashlib,re,subprocess,tarfile
from pathlib import Path
R=Path(__file__).resolve().parents[1];P=R/'private/nvidia-package';RUN=P/'NVIDIA-Linux-x86_64-620.70.06.run'
TEXT=(R/'private/src-nv/nvidia-macos-driver/package/fw_fetch.sh').read_text()
WANT=dict(re.findall(r'^\s+(\w+\.bin)\)\s+echo ([0-9a-f]{64})',TEXT,re.M));SHA=re.search(r'^SHA_RUN=([0-9a-f]{64})',TEXT,re.M)[1]
def main():
    h=hashlib.sha256()
    with RUN.open('rb') as f:
        while b:=f.read(1<<22):h.update(b)
    if h.hexdigest()!=SHA:raise SystemExit('STOPPED: the package is not the pinned one')
    if len(WANT)!=4:raise SystemExit('STOPPED: four checksums expected')
    with RUN.open('rb') as f:
        head=[f.readline() for _ in range(40)];skip=next(int(m[1]) for l in head if (m:=re.match(rb'skip=(\d+)$',l.strip())))
        f.seek(0)
        for _ in range(skip-1):f.readline()
        out=P/'firmware';out.mkdir(exist_ok=True);left=dict(WANT)
        z=subprocess.Popen([Path.home()/'.local/blade-toolchain/bin/zstd','-dc','--long=31'],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
        import shutil,threading
        def feed():
            try:shutil.copyfileobj(f,z.stdin,1<<20)
            except (BrokenPipeError,ValueError):pass
            finally:
                try:z.stdin.close()
                except BrokenPipeError:pass
        t=threading.Thread(target=feed);t.start()
        with tarfile.open(fileobj=z.stdout,mode='r|') as tar:
            for m in tar:
                name=m.name.rsplit('/',1)[-1]
                if m.isfile() and '/firmware/' in '/'+m.name and name in left:
                    data=tar.extractfile(m).read()
                    if hashlib.sha256(data).hexdigest()!=left.pop(name):raise SystemExit(f'STOPPED: {name} is not the pinned file')
                    (out/name).write_bytes(data);print(name,len(data)>>20,'MB, checksum right')
                    if not left:break
        z.kill();t.join()
        if left:raise SystemExit(f'STOPPED: not found: {sorted(left)}')
if __name__=='__main__':main()
