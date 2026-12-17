import hashlib,io,zipfile
from pathlib import Path
xapk=Path(r'C:\Users\mark1\AppData\Local\PVZ2PCNative\Downloads\PlantsVsZombies2-13.5.2-ROW.xapk')
dest=Path(r'C:\Users\mark1\AppData\Local\PVZ2PCNative\GameVersions\cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b')
expected={
 'libNimble.so':(69340,'25e971a1d9cc283284b24ed35ef4cc2151592e92e1399a0ee1a679e125f08586'),
 'libc++_shared.so':(963028,'af383654daf4cf0829615460419a180f84edd9d8bf51aa0f81ed0db811bf8491'),
}
with zipfile.ZipFile(xapk) as outer:
 apk_info=next(i for i in outer.infolist() if i.filename.lower().endswith('.apk'))
 with zipfile.ZipFile(io.BytesIO(outer.read(apk_info))) as apk:
  for name,(size,digest) in expected.items():
   entry=apk.getinfo('lib/armeabi-v7a/'+name)
   data=apk.read(entry)
   actual=hashlib.sha256(data).hexdigest()
   if len(data)!=size or actual!=digest: raise SystemExit(f'REJECT {name}: size={len(data)} sha256={actual}')
   target=dest/name
   if target.exists():
    existing=hashlib.sha256(target.read_bytes()).hexdigest()
    if existing!=digest: raise SystemExit(f'REJECT existing file differs: {target}')
    print(f'ALREADY_VERIFIED {name} bytes={size} sha256={digest}')
   else:
    target.write_bytes(data)
    print(f'EXTRACTED_VERIFIED {name} bytes={size} sha256={digest}')
