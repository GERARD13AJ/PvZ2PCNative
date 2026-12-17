#!/usr/bin/env python3
"""Independent, read-only inventory of the name trie used by RsbIndex."""
from __future__ import annotations
import argparse
import struct
from pathlib import Path

def u32(buf: bytes, off: int) -> int:
    return struct.unpack_from("<I", buf, off)[0]
def u24(buf: bytes, off: int) -> int:
    return buf[off] | (buf[off+1] << 8) | (buf[off+2] << 16)

def main() -> int:
    ap=argparse.ArgumentParser()
    ap.add_argument("obb",type=Path)
    args=ap.parse_args()
    size=args.obb.stat().st_size
    with args.obb.open("rb") as f:
        head=f.read(0x100)
        if len(head)!=0x100 or head[:4]!=b"1bsr":
            raise SystemExit("Not an RSB file (missing 1bsr header)")
        count=u32(head,0x28)
        info_off=u32(head,0x2c)
        stride=u32(head,0x30)
        if not count or stride<0x88 or info_off+count*stride>size:
            raise SystemExit(f"Invalid RSG table count={count} stride={stride}")
        f.seek(info_off)
        info=f.read(count*stride)
        if len(info)!=count*stride:
            raise SystemExit("Truncated RSG table")
        entries=[]
        skipped=0
        for index in range(count):
            rec=index*stride
            rsg_off=u32(info,rec+0x80)
            if not rsg_off:
                continue
            f.seek(rsg_off)
            hdr=f.read(0x60)
            if len(hdr)!=0x60:
                skipped+=1
                continue
            data_off=u32(info,rec+0x90)
            list_len=u32(hdr,0x48)
            list_beg=u32(hdr,0x4c)
            if not list_len or rsg_off+list_beg+list_len>size or list_len>(64<<20):
                skipped+=1
                continue
            f.seek(rsg_off+list_beg)
            trie=f.read(list_len)
            if len(trie)!=list_len:
                skipped+=1
                continue
            stack=[]
            name=bytearray()
            pos=0
            while pos+4<=list_len:
                ch=trie[pos]
                branch=u24(trie,pos+1)
                if ch==0:
                    if pos+16>list_len:
                        break
                    flag=u32(trie,pos+4)
                    off=u32(trie,pos+8)
                    length=u32(trie,pos+12)
                    if name:
                        entries.append((name.decode("latin-1"),flag,rsg_off+data_off+off,length,index))
                    pos+=16+(20 if flag==1 else 0)
                    if not stack:
                        if not name:
                            break
                        name.clear()
                        continue
                    prev,pos=stack.pop()
                    name=bytearray(prev)
                else:
                    if branch:
                        stack.append((bytes(name),branch*4))
                    name.append(ch)
                    pos+=4
    print(f"OBB: {args.obb}")
    print(f"Size: {size:,} bytes")
    print(f"RSGs: {count}; skipped malformed: {skipped}; indexed paths: {len(entries)}")
    matches=[e for e in entries if "PAK" in e[0].upper()]
    print(f"Names containing PAK: {len(matches)}")
    for n,flag,off,length,index in matches[:100]:
        print(f"  {n!r} flag={flag} obb_offset=0x{off:x} size=0x{length:x} rsg={index}")
    exact=[e for e in entries if e[0].replace("/","\\").upper()=="MAIN.PAK"]
    print("EXACT MAIN.PAK:", exact or "NOT PRESENT as an indexed RSG entry")
    print("SAMPLE ROOT-LEVEL NAMES:")
    for e in entries[:60]:
        print(" ",repr(e[0]))
    return 0

if __name__=="__main__":
    raise SystemExit(main())
