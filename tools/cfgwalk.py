"""Compare control flow and operations of differing functions, ignoring block layout.

Both versions of a function are walked in parallel from the entry, following
jumps, with registers, stack slots and compare operand order masked. What it
reports is a branch that tests something else, goes somewhere else, or a block
that computes something else: a likely error in the source rather than codegen.
A function with 0 divergences has the original's control flow and operations.
Switches are followed through their jump tables.
Masked, so not checked: call targets, long immediates and which stack slot is used.

Needs build/engine objects. Usage: python -I tools/cfgwalk.py [name substring ...]
Without a name it prints a summary of every DIFF function of the engine.
"""
import collections
import glob
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from macho import MachO  # noqa: E402
def dis(p,s):
    t=subprocess.run(["llvm-objdump","-d","--no-show-raw-insn","--disassemble-symbols="+s,p],capture_output=True,text=True).stdout
    L=[]
    for l in t.splitlines():
        m=re.match(r"^\s*([0-9a-f]+):\s+(.*)$",l)
        if m:
            x=re.sub(r"\s*##.*","",m.group(2)); x=re.sub(r"\s*<.*?>","",x); x=re.sub(r"\s+"," ",x).strip()
            if not x.startswith(("nop","xchg")): L.append((int(m.group(1),16),x))
    return L
INV={"je":"jne","jl":"jge","jle":"jg","jb":"jae","jbe":"ja","js":"jns","jp":"jnp"}; INV.update({v:k for k,v in INV.items()})
SW={"jl":"jg","jg":"jl","jle":"jge","jge":"jle","ja":"jb","jb":"ja","jae":"jbe","jbe":"jae","je":"je","jne":"jne"}
R=re.compile(r"%(e?[abcd]x|[abcd][lh]|e?[sd]i|e?bp|xmm\d)")
def key(x):
    if x.startswith("call"): return "call" if "*" not in x else "call*"+re.sub(R,"r",x)
    x=R.sub("%r",x); x=re.sub(r"-?0x[0-9a-f]+\(%esp\)","S",x)
    x=re.sub(r"\$0x[0-9a-f]{4,}","$A",x); x=re.sub(r"(?<![$\w-])0x[0-9a-f]{3,}(?=$|,)","A",x)
    x=re.sub(r"^movl %r, %r$","",x)
    x=re.sub(r"^(cmpl|testl|ucomiss|comiss) (.*), (\S+|\(.*\))$",lambda m:m.group(1)+" "+" | ".join(sorted([m.group(2),m.group(3)])),x)
    return x
_M={}
def macho(p):
    if p not in _M: _M[p]=MachO(p)
    return _M[p]
class G:
    def __init__(s,p,n):
        s.m=macho(p); s.L=dis(p,n); s.ix={a:i for i,(a,_) in enumerate(s.L)}; s.k=[key(x) for _,x in s.L]
    def tgt(s,i):
        m=re.search(r"0x([0-9a-f]+)$",s.L[i][1])
        if not m: return None
        t=int(m.group(1),16)
        while t not in s.ix and t<s.L[-1][0]: t+=1
        return s.ix.get(t)
    def table(s,i):         # targets of a switch's jump table
        m=re.match(r"jmpl \*0x([0-9a-f]+)\(,",s.L[i][1])
        if not m: return None
        n=None
        for q in range(i-1,max(i-12,-1),-1):
            c=re.match(r"cmpl \$0x([0-9a-f]+), ",s.L[q][1])
            if c: n=int(c.group(1),16)+1; break
        if not n or n>2000: return None
        r=[]
        for q in range(n):
            t=int.from_bytes(s.m.read(int(m.group(1),16)+4*q,4),"little")
            while t not in s.ix and t<s.L[-1][0] and t>=s.L[0][0]: t+=1
            if t not in s.ix: return None
            r.append(s.ix[t])
        return r
    def norm(s,i):          # follow jmps and drop reg-reg moves
        n=0
        while i is not None and i<len(s.L) and n<50:
            x=s.L[i][1]
            if x.startswith("jmp") and "*" not in x: i=s.tgt(i)
            elif s.k[i]=="": i+=1
            else: return i
            n+=1
        return None
    def seq(s,i,n):         # straight-line window following jmps, stops at jcc
        r=[]
        while len(r)<n:
            i=s.norm(i)
            if i is None: break
            r.append(i)
            if s.L[i][1][0]=="j" or s.L[i][1].startswith("ret"): break
            i+=1
        return r
def walk(a,b):
    st=[(0,0)]; seen=set(); div=[]
    while st:
        i,j=st.pop(); i=a.norm(i); j=b.norm(j)
        if i is None or j is None or (i,j) in seen: continue
        seen.add((i,j)); x=a.L[i][1]; y=b.L[j][1]
        if x[0]=="j" and y[0]=="j" and "*" not in x and "*" not in y:
            c,d=x.split()[0],y.split()[0]
            if c==d or SW.get(c)==d: st+=[(i+1,j+1),(a.tgt(i),b.tgt(j))]
            elif INV.get(c)==d or SW.get(INV.get(c))==d: st+=[(i+1,b.tgt(j)),(a.tgt(i),j+1)]
            else: div.append((i,j,"cond"))
            continue
        if x.startswith("jmpl *") and y.startswith("jmpl *"):
            p,q=a.table(i),b.table(j)
            if p is None or q is None or len(p)!=len(q): div.append((i,j,"switch not followed %s %s"%(p and len(p),q and len(q))))
            else: st+=list(zip(p,q))
            continue
        if a.k[i]==b.k[j] and x[0]!="j":
            if not x.startswith("ret"): st.append((i+1,j+1))
            continue
        # resync at the end of both straight-line windows
        sa,sb=a.seq(i,40),b.seq(j,40)
        ea,eb=a.L[sa[-1]][1],b.L[sb[-1]][1]
        ka=sorted(a.k[q] for q in sa[:-1]); kb=sorted(b.k[q] for q in sb[:-1])
        ca,cb=collections.Counter(ka),collections.Counter(kb)
        junk=lambda k: re.match(r"^mov(l|ss|aps) (S|%r), (S|%r)$",k) or k.startswith("leal")
        d1=[k for k in (ca-cb).elements() if not junk(k)]; d2=[k for k in (cb-ca).elements() if not junk(k)]
        ja=ea[0]=="j"; jb=eb[0]=="j"
        if ja and jb:
            if d1 or d2: div.append((i,j,"ops -%s +%s"%(d1[:4],d2[:4])))
            st.append((sa[-1],sb[-1])) if len(d1)+len(d2)<=8 else None
        elif ea.startswith("ret") and eb.startswith("ret"):
            if d1 or d2: div.append((i,j,"ret -%s +%s"%(d1[:4],d2[:4])))
        else: div.append((i,j,"kind %s / %s -%s +%s"%(ea[:20],eb[:20],d1[:3],d2[:3])))
    return div,len(seen)
if __name__=="__main__":
    os.chdir(ROOT)
    only=sys.argv[1:]; st=set(l.split()[3] for l in open("config/PREY/status.txt") if " DIFF" in l)
    order=[l.split()[0] for l in open("config/PREY/linkorder.txt") if l.strip() and not l.startswith("#")]
    todo=[]
    for o in order:
        f="build/engine/"+o
        if os.path.exists(f):
            todo+=[(o,y.name) for y in MachO(f).symbols if y.defined and y.name in st]
    seen=set()
    for o,s in todo:
        if s in seen or (only and not any(k in s for k in only)): continue
        seen.add(s)
        a=G("orig/PREY_i386",s); b=G("build/engine/"+o,s)
        if not a.L or not b.L: print("??",o,s[:70]); continue
        d,n=walk(a,b); hard=[x for x in d if x[2]!=""]
        print("%3d div %4d/%4d walked %s %s"%(len(hard),n,len(a.L),o,s[:80]))
        for x in hard[:(6 if not only else 80)]: print("      #%d/#%d %s | %s | %s"%(x[0],x[1],x[2][:190],a.L[x[0]][1][:40],b.L[x[1]][1][:40]))
