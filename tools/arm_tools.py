#!/usr/bin/env python3
"""The ARM halves of macOS's own command-line tools against their Intel halves: same work, same answer? arm_tools.py OUTFOLDER_OF_TRANSLATOR   Private copies in build/armtools; nothing is installed."""
import os,struct,subprocess,sys,time,hashlib
from concurrent.futures import ThreadPoolExecutor
W=os.path.abspath('build/armtools');os.makedirs(W+'/arm',exist_ok=True);os.makedirs(W+'/in',exist_ok=True)
def half(p):
    q=W+'/arm/'+os.path.basename(p)
    if os.path.exists(q):return q
    with open(p,'rb') as h:
        m=h.read(8)
        if m[:4]!=b'\xca\xfe\xba\xbe':return None
        t=h.read(20*struct.unpack('>I',m[4:])[0])
        for i in range(len(t)//20):
            c,s,o,n,_=struct.unpack_from('>5I',t,20*i)
            if c==0x0100000c:h.seek(o);b=h.read(n);open(q,'wb').write(b);os.chmod(q,0o755);return q
D=W+'/in';words=D+'/words'
if not os.path.exists(D+'/big'):
    import random;r=random.Random(5);w=[''.join(r.choice('abcdefghijklmnopqrstuvwxyz') for _ in range(r.randint(2,11))) for _ in range(9000)]
    open(words,'w').write('\n'.join(w)+'\n')
    with open(D+'/big','w') as f:
        for i in range(120000):f.write(f'{i} {r.choice(w)} {r.choice(w)} {r.random():.6f} {r.randint(-10**9,10**9)}\n')
    open(D+'/a.json','w').write('{"a":[1,2.5,"x\\u00e9"],"b":{"c":null,"d":true}}');open(D+'/a.pl','w').write('''use strict;use Digest::SHA qw(sha256_hex);use List::Util qw(sum shuffle);use POSIX;use Storable qw(dclone);use Encode;my %h;open my $f,"<",$ARGV[0];while(<$f>){my @a=split;$h{$a[1]}+=$a[3];$h{$a[2]}.="x" if $a[4]<0&&0}
my $s=join ",",map{sprintf"%s=%.3f",$_,$h{$_}}sort keys %h;print sha256_hex($s),"\\n";my $n=0;for my $i(1..400000){$n=($n*31+$i)%1000003}print "$n\\n";printf "%.12g %s %e\\n",exp(1)*sin(2),strftime("%Y",gmtime 0),1/3;my $c=dclone(\\%h);print scalar(keys %$c),"\\n";(my $t="abc "x1000)=~s/(\\w)(\\w)/$2$1/g;print length $t,substr($t,0,9),"\\n";print encode("UTF-8","\\x{263a}"),"\\n";eval{die{a=>1}};print $@->{a},"\\n";''')
B=D+'/big'
T=[('/usr/bin/awk',['{s[$2]+=$4;n+=length($3)}END{for(k in s)t+=s[k];printf "%.6f %d %s\\n",t,n,sin(1)}',B]),('/usr/bin/sed',['-E','s/([a-z]+) ([a-z]+)/\\2 \\1/;s/[0-9]+$/N/',B]),('/usr/bin/grep',['-cE','(ab|cd).*[xyz]{2}',B]),('/usr/bin/grep',['-c','-i','QU',B]),
('/usr/bin/sort',['-k2,2','-k4,4n',B]),('/usr/bin/sort',['-n','-k5',B]),('/usr/bin/uniq',['-c',words]),('/usr/bin/cut',['-d',' ','-f2,4',B]),('/usr/bin/tr',['a-z','A-Z']),('/usr/bin/wc',[B]),('/usr/bin/bc',['-l']),('/usr/bin/dc',['-e','2 400^p 3 300^ 7 77^%p 200k 2vp']),
('/usr/bin/gzip',['-9nc',B]),('/usr/bin/bzip2',['-c',B]),('/usr/bin/openssl',['dgst','-sha512',B]),('/usr/bin/openssl',['dgst','-md5',B]),('/usr/bin/openssl',['enc','-aes-256-cbc','-K','00'*32,'-iv','11'*16,'-in',B]),('/usr/bin/openssl',['enc','-chacha20','-K','00'*32,'-iv','11'*16,'-in',B]),
('/usr/bin/shasum',['-a','256',B]),('/sbin/md5',['-q',B]),('/usr/bin/cksum',[B]),('/usr/bin/perl',[D+'/a.pl',B]),('/usr/bin/sqlite3',[':memory:',"create table t(a int,b text,c real);with recursive n(i) as(select 1 union all select i+1 from n where i<60000) insert into t select i,hex(i*7919),i/3.0 from n;create index x on t(b);select count(*),sum(c),max(b),group_concat(substr(b,1,1)) from(select * from t order by b limit 50);select sum(length(b)),avg(c) from t where b like '%A%';select json_extract('{\"a\":[1,2]}','$.a[1]');"]),
('/bin/bash',['-c','s=0;for((i=0;i<60000;i++));do s=$(((s*31+i)%99991));done;echo $s;a=(5 3 9);echo ${a[@]/3/x} ${#a[@]};[[ abc123 =~ ([a-z]+)([0-9]+) ]]&&echo ${BASH_REMATCH[2]};printf "%.5f %q\\n" 3.14159265 "a b"']),
('/bin/zsh',['-fc','s=0;for i in {1..60000};do s=$(((s*31+i)%99991));done;echo $s;a=(5 3 9);echo ${(on)a} ${#a};print -r -- ${(q):-a b};echo $((sqrt(2)))']),('/bin/ksh',['-c','s=0;i=0;while((i<60000));do ((s=(s*31+i)%99991));((i++));done;echo $s $((sin(1.0)))']),('/bin/dash',['-c','i=0;while [ $i -lt 30000 ];do i=$((i+1));done;echo $i']),
('/usr/bin/plutil',['-convert','xml1','-o','-',D+'/a.json']),('/usr/bin/plutil',['-convert','binary1','-o','-',D+'/a.json']),('/usr/bin/tar',['-cf','-','--options','','-C',D,'words']),('/usr/bin/xxd',[words]),('/usr/bin/od',['-tx1z',words]),('/usr/bin/hexdump',['-C',words]),('/usr/bin/base64',['-i',B]),('/usr/bin/uuencode',['-m',words,'x']),('/usr/bin/diff',[words,D+'/a.pl']),
('/usr/bin/iconv',['-f','UTF-8','-t','UTF-16LE',words]),('/usr/bin/tclsh',[]),('/usr/bin/xmllint',['--version']),('/usr/bin/file',[words,D+'/a.json']),('/usr/bin/fold',['-w','40',words]),('/usr/bin/fmt',[words]),('/usr/bin/nl',[words]),('/usr/bin/pr',['-t','-3',words]),('/usr/bin/paste',[words,words]),('/usr/bin/join',[words,words]),('/usr/bin/comm',[words,words]),('/usr/bin/look',['a',words]),('/usr/bin/rev',[words]),('/usr/bin/expand',[words]),('/usr/bin/jot',['1000','1','100']),('/usr/bin/seq',['1','0.5','2000']),('/bin/expr',['(','77','*','3',')','%','10']),('/usr/bin/printf',['%.10f %e %s %x\\n','3.3','2e9','q','255']),('/usr/bin/cal',['2026']),('/bin/date',['-u','-r','1000000000']),('/usr/bin/m4',[]),('/usr/bin/vis',[words]),('/usr/bin/jq',['-c','.a|map(tostring)|join("-")',D+'/a.json']),('/usr/bin/factor',['1234567890123','600851475143']),('/usr/bin/units',['5 miles','km']),('/usr/bin/zip',['-X','-q','-',D+'/a.json']),('/usr/bin/unzip',['-v']),('/usr/bin/curl',['-s','file://'+words]),('/usr/bin/ruby',['-e','h=Hash.new(0);File.foreach(ARGV[0]){|l|a=l.split;h[a[1]]+=a[3].to_f};puts h.size,h.sort.first(3).inspect;puts (1..200).inject(:*);puts "é".unpack("U*").inspect;begin;raise "x";rescue=>e;puts e.message;end',B]),('/usr/bin/textutil',['-convert','html','-stdout',words]),('/usr/bin/osascript',['-e','set x to 0','-e','repeat with i from 1 to 20000','-e','set x to (x*31+i) mod 99991','-e','end repeat','-e','x as text']),('/usr/bin/osascript',['-l','JavaScript','-e','var x=0;for(var i=0;i<3000000;i++)x=(x*31+i)%99991;var o={};for(i=0;i<50000;i++)o["k"+i%777]=i;JSON.stringify([x,Object.keys(o).length,[3,1,2].sort(),"aXb".replace(/x/i,"-"),Math.sin(1)])']),('/usr/bin/swift-demangle',['$s4main3FooV3barSiyF']),('/usr/bin/sips',['--help']),('/usr/bin/mdls',['-name','kMDItemFSName',words]),('/usr/bin/tidy',['-v']),('/usr/bin/xsltproc',['--version']),('/usr/bin/nslookup',['-version']),('/usr/bin/ssh',['-V']),('/usr/bin/ssh-keygen',['-Q','key']),('/usr/bin/defaults',['read',D+'/none']),('/usr/bin/lua',['-v']),('/usr/bin/what',[words]),('/usr/bin/bzcat',['--help']),('/usr/bin/compress',['-c',B]),('/usr/bin/xz',['--version']),('/usr/bin/find',[D,'-name','*.json']),('/bin/ls',['-l','/System/Library']),('/bin/cat',[B]),('/usr/bin/tail',['-n','5',B]),('/usr/bin/head',['-c','99999',B]),('/usr/bin/column',['-t',words]),('/usr/bin/stat',['-f','%z',B]),('/usr/bin/tsort',[]),('/usr/bin/locale',['-a']),('/usr/bin/id',['-un']),('/usr/bin/lipo',['-info','/bin/ls'])]
IN={'tr':open(words,'rb').read(),'bc':b'scale=300\n4*a(1)\ne(1)\n2^500\n','m4':b'define(`f',"tclsh":b'set s 0;for {set i 0} {$i<100000} {incr i} {set s [expr {($s*31+$i)%99991}]};puts $s;puts [expr sin(1)];puts [lsort {c a b}]','tsort':b'a b\nb c\n'}
IN['m4']=b"define(`f',`ifelse($1,0,1,`eval($1*f(decr($1)))')')f(10) eval(7**5)\n"
lib=os.path.abspath(sys.argv[1])
def run(x,a,i,e):
    t=time.time()
    try:r=subprocess.run([x]+a,input=i,capture_output=True,timeout=40,env=e,cwd=D);return r.returncode,r.stdout.replace(W.encode()+b'/arm/',b'/usr/bin/'),r.stderr,time.time()-t
    except subprocess.TimeoutExpired:return 'STOOD STILL',b'',b'',40.
def one(k):
    p,a=k;n=os.path.basename(p);q=os.path.exists(p) and half(p)
    if not q:return
    i=IN.get(n,b'');e={**os.environ,'LC_ALL':'en_US.UTF-8'};A=run(p,a,i,e);B_=run(q,a,i,{**e,'DYLD_LIBRARY_PATH':lib});B_=B_ if B_[0]!='STOOD STILL' else B_
    C=run(q,a,i,{**e,'DYLD_LIBRARY_PATH':lib});same=A[:2]==C[:2];return n,a[0][:18] if a else '',same,A,C
with ThreadPoolExecutor(3) as x:R=[r for r in x.map(one,T) if r]
for n,a,s,A,C in R:
    if not s:print(f'DIFFERENT {n} {a}: Intel {A[0]} {A[1][:90]!r} | ARM {C[0]} {C[1][:90]!r} {C[2][:200]!r}')
print(len(R),'tools,',sum(r[2] for r in R),'the same');L=[r for r in R if r[2] and r[3][3]>.15];L.sort(key=lambda r:-r[4][3]/r[3][3])
for n,a,s,A,C in L[:14]:print(f'  {n:10s} {a:18s} Intel {A[3]:6.2f} s, ARM {C[3]:6.2f} s, {C[3]/A[3]:5.2f} times')
