"""Compare the functions of the Windows originals in orig/, with addresses blanked.

Functions are split at int3 padding, so the counts are close, not exact.
Run from the repository root.
"""
import struct,re,collections
def load(p):
    d=open(p,'rb').read(); pe=struct.unpack_from('<I',d,60)[0]; n=struct.unpack_from('<H',d,pe+6)[0]; o=struct.unpack_from('<H',d,pe+20)[0]; base=struct.unpack_from('<I',d,pe+52)[0]
    S={}
    for i in range(n):
        q=pe+24+o+40*i; S[d[q:q+8].rstrip(b'\0').decode()]=struct.unpack_from('<4I',d,q+8)
    vs,va,rs,ro=S['.text']; t=bytearray(d[ro:ro+min(vs,rs)])
    rva,rsz=struct.unpack_from('<II',d,pe+120+40); r=[s for s in S.values() if s[1]<=rva<s[1]+max(s[0],s[2])][0]; i=r[3]+rva-r[1]; e=i+rsz; nrel=0
    while i<e:
        pg,sz=struct.unpack_from('<II',d,i)
        if not sz: break
        for k in range(i+8,i+sz,2):
            x=struct.unpack_from('<H',d,k)[0]
            if x>>12==3:
                a=pg+(x&0xfff)-va
                if 0<=a<len(t)-4: t[a:a+4]=b'\0\0\0\0'; nrel+=1
        i+=sz
    F=[]; pos=0
    for m in re.finditer(rb'\xcc{1,15}(?=[^\xcc])',bytes(t)):
        if m.end()%16==0:
            f=bytes(t[pos:m.start()])
            if len(f)>=5: F.append((va+pos,f))
            pos=m.end()
    F.append((va+pos,bytes(t[pos:])))
    return F
def norm(f):
    # blank call/jmp rel32 that leave the function
    b=bytearray(f); i=0
    while i<len(b)-5:
        if b[i] in(0xe8,0xe9):
            x=i+5+struct.unpack_from('<i',b,i+1)[0]
            if not 0<=x<len(b) and abs(x)<0x400000: b[i+1:i+5]=b'\0\0\0\0'; i+=5; continue
        i+=1
    return bytes(b)
X={k:[(a,norm(f)) for a,f in load(p)] for k,p in (('client','orig/prey.exe'),('server','orig/PREYDed.exe'),('dll06','orig/gamex86_2006-09-18.dll'),('dll07','orig/gamex86_2007-09-20.dll'))}
for k,F in X.items(): print(k,len(F),'functions',sum(len(f) for a,f in F),'bytes')
def cmp(a,b):
    s=collections.Counter(f for _,f in X[b]); same=[f for _,f in X[a] if f in s]; A=X[a]
    print('%s functions also in %s: %d of %d (%.0f%%), %.0f%% of bytes'%(a,b,len(same),len(A),100*len(same)/len(A),100*sum(map(len,same))/sum(len(f) for _,f in A)))
cmp('server','client'); cmp('client','server'); cmp('dll07','dll06'); cmp('dll06','dll07')
