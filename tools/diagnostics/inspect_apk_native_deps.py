import io,zipfile,struct,hashlib
from pathlib import Path
def inspect(data):
 if data[:4]!=b'\x7fELF' or data[4]!=1 or data[5]!=1: return ['not ELF32 little']
 phoff=struct.unpack_from('<I',data,28)[0]; ents,num=struct.unpack_from('<HH',data,42)
 ph=[]
 for i in range(num):
  x=struct.unpack_from('<IIIIIIII',data,phoff+i*ents);typ,off,va,pa,fs,ms,fl,al=x
  ph.append((typ,off,va,fs,ms))
  if typ==2: dyn=(va,ms)
 span=max(va+ms for typ,off,va,fs,ms in ph if typ==1)
 mem=bytearray(span)
 for typ,off,va,fs,ms in ph:
  if typ==1:mem[va:va+fs]=data[off:off+fs]
 va,sz=dyn
 tags={};needed=[];strtab=0
 for o in range(va,va+sz,8):
  tag,val=struct.unpack_from('<iI',mem,o)
  if tag==0:break
  tags.setdefault(tag,[]).append(val)
 strtab=tags.get(5,[0])[0]
 for no in tags.get(1,[]):
  e=mem.find(0,strtab+no)
  needed.append(bytes(mem[strtab+no:e]).decode('utf-8','replace'))
 soname=b''
 if 14 in tags:
  no=tags[14][0];e=mem.find(0,strtab+no);soname=bytes(mem[strtab+no:e])
 return needed,soname.decode('utf-8','replace')
xapk=Path(r'C:\Users\mark1\AppData\Local\PVZ2PCNative\Downloads\PlantsVsZombies2-13.5.2-ROW.xapk')
with zipfile.ZipFile(xapk) as outer:
 apk_info=next(i for i in outer.infolist() if i.filename.lower().endswith('.apk'))
 with zipfile.ZipFile(io.BytesIO(outer.read(apk_info))) as apk:
  libs=[i for i in apk.infolist() if i.filename.startswith('lib/armeabi-v7a/') and i.filename.endswith('.so')]
  print('ARM32_NATIVE_LIBRARY_COUNT',len(libs))
  for i in libs:
   data=apk.read(i)
   deps,soname=inspect(data)
   print(f'{i.filename} bytes={len(data)} sha256={hashlib.sha256(data).hexdigest()} soname={soname}')
   print('  DT_NEEDED='+(', '.join(deps) if deps else '(none)'))
