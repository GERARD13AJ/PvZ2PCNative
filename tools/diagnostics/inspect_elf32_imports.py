import struct,sys
from pathlib import Path
PT_LOAD,PT_DYNAMIC=1,2
DT_NULL,DT_HASH,DT_STRTAB,DT_SYMTAB,DT_RELA,DT_RELASZ,DT_STRSZ,DT_SYMENT,DT_REL,DT_RELSZ,DT_RELENT,DT_JMPREL,DT_PLTRELSZ,DT_PLTREL,DT_GNU_HASH=0,4,5,6,7,8,10,11,17,18,19,23,2,20,0x6ffffef5
MAX=1<<20
def u32(b,o): return struct.unpack_from("<I",b,o)[0]
def ok(span,a,n): return a<=span and n<=span-a
def main(path):
 b=Path(path).read_bytes()
 if b[:4]!=b"\x7fELF" or b[4]!=1 or b[5]!=1: raise ValueError("Expected little-endian ELF32")
 mach=struct.unpack_from("<H",b,18)[0]
 phoff=u32(b,28); ents,num=struct.unpack_from("<HH",b,42)
 if mach!=40 or ents!=32 or phoff+ents*num>len(b): raise ValueError("Invalid ARM32 program headers")
 ph=[]; span=0; dyn=None
 for i in range(num):
  x=struct.unpack_from("<IIIIIIII",b,phoff+i*ents); typ,off,va,pa,fs,ms,flags,al=x
  ph.append((typ,off,va,fs,ms))
  if typ==PT_LOAD:
   if fs>ms or off+fs>len(b): raise ValueError("Bad PT_LOAD")
   span=max(span,va+ms)
  elif typ==PT_DYNAMIC: dyn=(va,ms)
 if dyn is None: raise ValueError("No PT_DYNAMIC")
 m=bytearray(span)
 for typ,off,va,fs,ms in ph:
  if typ==PT_LOAD:m[va:va+fs]=b[off:off+fs]
 dv,ds=dyn
 if not ok(span,dv,ds) or ds%8: raise ValueError("Bad dynamic range")
 tags={}; nul=False
 for o in range(dv,dv+ds,8):
  tag,val=struct.unpack_from("<iI",m,o)
  if tag==DT_NULL:nul=True;break
  tags[tag]=val
 if not nul:raise ValueError("Missing DT_NULL")
 for tag in (DT_STRTAB,DT_STRSZ,DT_SYMTAB,DT_SYMENT):
  if tag not in tags:raise ValueError(f"Missing dynamic tag {tag}")
 st,ss,sy,se=tags[DT_STRTAB],tags[DT_STRSZ],tags[DT_SYMTAB],tags[DT_SYMENT]
 if se!=16 or not ok(span,st,ss):raise ValueError("Bad dynstr/dynsym")
 if DT_HASH in tags:
  h=tags[DT_HASH]
  if not ok(span,h,8):raise ValueError("Bad DT_HASH")
  count=u32(m,h+4); meth="DT_HASH"
 elif DT_GNU_HASH in tags:
  h=tags[DT_GNU_HASH]
  if not ok(span,h,16):raise ValueError("Bad GNU hash")
  nb,so,bs,shift=struct.unpack_from("<IIII",m,h)
  if not nb or not bs or bs&(bs-1) or not 0<so<=MAX or nb>MAX or bs>MAX:raise ValueError("Bad GNU hash header")
  bo=h+16+bs*4; co=bo+nb*4
  if co>span:raise ValueError("Bad buckets range")
  highest=0
  for i in range(nb):
   buck=u32(m,bo+i*4)
   if buck and (buck<so or buck>=MAX):raise ValueError(f"Bad bucket {buck}")
   highest=max(highest,buck)
  if not highest:count=so
  else:
   ci=highest-so; idx=highest; cap=min((span-co)//4,MAX-so)
   for _ in range(min(cap,MAX)):
    if ci>=cap:break
    hsh=u32(m,co+ci*4);idx+=1
    if hsh&1:count=idx;break
    ci+=1
   else:raise ValueError("Unterminated GNU hash")
  meth="DT_GNU_HASH"
 else:raise ValueError("No hash")
 if not 0<count<=MAX or not ok(span,sy,count*16):raise ValueError(f"Bad symbol count {count}")
 def s(off):
  if off>=ss:raise ValueError("Bad dynstr offset")
  e=m.find(0,st+off,st+ss)
  if e<0:raise ValueError("Unterminated dynstr")
  return bytes(m[st+off:e]).decode("utf-8","replace")
 syms=[]
 for i in range(count):
  no,val,size,info,other,sh=struct.unpack_from("<IIIBBH",m,sy+i*16)
  syms.append((s(no),size,info&15,sh))
 rels=[]
 for tag,sz,ent,label in ((DT_REL,DT_RELSZ,8,"DT_REL"),(DT_JMPREL,DT_PLTRELSZ,8,"DT_JMPREL")):
  if tag in tags or sz in tags:
   va,n=tags.get(tag,0),tags.get(sz,0)
   if n%ent or not ok(span,va,n):raise ValueError(f"Bad {label}")
   if n:rels.append((label,va,n))
 objects={}; func=set(); rcount=0
 for label,va,n in rels:
  for o in range(va,va+n,8):
   ro,ri=struct.unpack_from("<II",m,o); si=ri>>8; rcount+=1
   if si==0:continue
   if si>=count:raise ValueError(f"Symbol ref {si} outside dynsym")
   name,size,typ,sh=syms[si]
   if sh==0 and name:
    if typ==1:objects.setdefault(name,set()).add(size)
    else:func.add(name)
 print(f"ELF={Path(path).name} FILE_BYTES={len(b)} LOAD_SPAN=0x{span:x}")
 print(f"HASH={meth} DYNAMIC_SYMBOLS={count} RELOCATIONS={rcount} RELOC_TABLES={[(x,n//8) for x,_,n in rels]}")
 print(f"UNDEFINED_OBJECT_NAMES={len(objects)} UNDEFINED_FUNCTION_NAMES={len(func)}")
 print("OBJECT_IMPORTS:")
 for name in sorted(objects):print(f"  {name} sizes={sorted(objects[name])}")
if __name__=="__main__":
 try:main(sys.argv[1])
 except Exception as e:print("ERROR:",e);sys.exit(2)
