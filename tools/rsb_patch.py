"""Replace resource groups inside a private COPY of the game package.

New groups are appended after the last byte; only the group's own rows in the
package and pool tables, its texture row, its manifest records and the name of a
renamed file change. The original
package is never opened for writing: Package() refuses a path that is not a copy
made by it (a .copy-of file beside it says which file it came from).
"""
from __future__ import annotations

import shutil
import struct
import zlib
from pathlib import Path

import newton
import rton_dump
import rton_write
from build_last_world import Obb, u32

MANIFEST = "__MANIFESTGROUP__"


def pad(data: bytes, to: int = 4096) -> bytes:
    return data + b"\0" * (-len(data) % to)


def rename(trie: bytes, old: str, new: str) -> bytes:
    """A file index with one name changed, in the same room. An index is a tree of
    4-byte steps, a character and the step to try when it is another one, and after
    each name its row. The new name must end like the old one where they part."""
    t = bytearray(trie)

    def follow(name: str) -> tuple[int, int, int]:
        """(characters found, last step tried, step that led to it by its branch)"""
        at, came = 0, -1
        for n, c in enumerate(name + "\0"):
            while chr(t[at]) != c:
                step = u32(t, at) >> 8
                if step == 0:
                    return n, at, came
                at, came = step * 4, at
            at += 4
        return len(name) + 1, at, came

    n, end, _ = follow(new)
    if n > len(new):
        raise ValueError(f"{new} exists already")
    tail = new[n:] + "\0"
    found, after, came = follow(old)
    start = after - len(tail) * 4
    steps = [u32(t, start + 4 * i) for i in range(len(tail))]
    if found <= len(old) or came < 0 or u32(t, came) >> 8 != start // 4 or any(w >> 8 for w in steps[1:]):
        raise ValueError(f"{old} does not end in steps of its own as long as {tail!r}")
    struct.pack_into("<I", t, came, (u32(t, came) & 255) | (steps[0] >> 8) << 8)
    struct.pack_into(f"<{len(tail)}I", t, start, *map(ord, tail))
    n, end, _ = follow(new)
    if n <= len(new):
        struct.pack_into("<I", t, end, (u32(t, end) & 255) | (start // 4) << 8)
    if follow(new)[:2] != (len(new) + 1, after) or follow(old)[0] > len(old):
        raise ValueError(f"{old} could not be renamed")
    return bytes(t)


def make_copy(source: Path, copy: Path) -> None:
    note = copy.with_suffix(".copy-of")
    if not (copy.exists() and note.exists()):
        shutil.copyfile(source, copy)
        note.write_text(f"{source}\n{source.stat().st_size}\n", encoding="utf-8")


class Package:
    def __init__(self, source: Path, copy: Path) -> None:
        if source.resolve() == copy.resolve():
            raise ValueError("the copy must not be the original package")
        make_copy(source, copy)
        size = int(copy.with_suffix(".copy-of").read_text(encoding="utf-8").splitlines()[1])
        self.original = Obb(source)
        self.f = copy.open("r+b")
        self.f.truncate(size)              # forget what an earlier run appended
        head = self._read(0, 0x70)
        self.table, self.ptx_table = u32(head, 0x2C), u32(head, 0x58)
        self.names = u32(head, 0x14), u32(head, 0x10)
        self.original.f.seek(self.names[0])
        self.index = self.original.f.read(self.names[1])
        self._put(self.names[0], self.index)
        self.pools, self.pool_stride = u32(head, 0x4C), u32(head, 0x50)
        self._put(self.table, self.original.info)
        self._put(self.ptx_table, self.original.ptx)
        self.original.f.seek(self.pools)
        self.original_pools = self.original.f.read(u32(head, 0x48) * self.pool_stride)
        self._put(self.pools, self.original_pools)
        self.end = size
        entries, _, offset, header = self.original.group(MANIFEST)
        self.begin = u32(header, 0x18)
        self.new: dict[str, int] = {}
        self.renamed: dict[str, dict] = {}
        self.touched: set[str] = set()
        self.newton = next((name, at, size) for name, _, at, size in entries if name.upper().endswith(".NEWTON"))
        self.original.f.seek(offset + self.begin + self.newton[1])
        self.manifest = newton.parse(self.original.f.read(self.newton[2]))
        self.rows = {}
        for i in range(self.original.count):
            name = self.original.info[i * self.original.stride:][:0x80].split(b"\0")[0].decode("latin-1")
            self.rows[name.lower()] = i

    def _read(self, at: int, n: int) -> bytes:
        self.f.seek(at)
        return self.f.read(n)

    def _put(self, at: int, data: bytes) -> None:
        self.f.seek(at)
        self.f.write(data)

    def replace(self, group: str, files: dict[str, bytes] | None = None, texture: tuple[int, int, bytes] | None = None,
                names: dict[str, str] | None = None) -> None:
        """files: new contents by file name. texture: (width, height, RGBA) of its single atlas.
        names: files that get another name (upper case paths, old to new)."""
        entries, first, offset, header = self.original.group(group)
        self.original.f.seek(offset)
        head = bytearray(self.original.f.read(u32(header, 0x14)))
        trie, lists = u32(header, 0x4C), u32(header, 0x48)
        flags, before = u32(header, 0x10), bytes(head)

        def entry(kind: int, old: tuple[int, int], new: tuple[int, int]) -> int:
            mark = struct.pack("<III", kind, *old)
            at = before.find(mark, trie, trie + lists)   # as it was: a new place can look like another file's old one
            if at < 0 or before.find(mark, at + 1, trie + lists) >= 0:
                raise ValueError(f"{group}: file entry not found once")
            struct.pack_into("<III", head, at, kind, *new)
            return at

        part0, part1 = bytearray(), b""
        unknown = set(files or {}) - {e[0] for e in entries}
        if unknown:
            raise ValueError(f"{group}: no such files: {sorted(unknown)}")
        if any(e[1] == 0 for e in entries):
            old = self.original._part(offset, u32(header, 0x18), u32(header, 0x1C) or u32(header, 0x20))
            for name, kind, at, size in entries:
                if kind == 0:
                    data = (files or {}).get(name, old[at:at + size])
                    entry(0, (at, size), (len(part0), len(data)))
                    part0 += pad(data)
        if texture is not None:
            w, h, rgba = texture
            _, _, at, size = next(e for e in entries if e[1] == 1)
            place = entry(1, (at, size), (0, len(rgba)))
            if struct.unpack_from("<2I", head, place + 24) != struct.unpack_from("<2I", self.original.ptx, first * self.original.ptx_stride):
                raise ValueError(f"{group}: unexpected texture entry")
            struct.pack_into("<2I", head, place + 24, w, h)
            part1 = pad(rgba)
            self._put(self.ptx_table + first * self.original.ptx_stride, struct.pack("<4I", w, h, w * 4, 0))
        if names:
            head[trie:trie + lists] = self._renamed(group, bytes(head[trie:trie + lists]), names)
        begin = u32(header, 0x14)
        z0 = pad(zlib.compress(part0, 6)) if part0 and flags & 2 else part0
        z1 = pad(zlib.compress(part1, 6)) if part1 and flags & 1 else part1
        if not part0:                      # the original's own empty first part
            self.original.f.seek(offset + begin)
            z0 = self.original.f.read(u32(header, 0x1C))
        fields = (begin, len(z0), len(part0), 0, begin + len(z0), len(z1), len(part1))
        struct.pack_into("<7I", head, 0x18, *fields)
        row = self.table + self.rows[group.lower()] * self.original.stride
        body = bytes(head[:begin]) + z0 + z1
        old_row = self.original.info[self.rows[group.lower()] * self.original.stride:][:self.original.stride]
        new_row = bytearray(old_row)
        struct.pack_into("<II", new_row, 0x80, self.end, len(body))
        struct.pack_into("<4I", new_row, 0x98, len(z0), len(part0), len(part0), begin + len(z0))
        struct.pack_into("<2I", new_row, 0xA8, len(z1), len(part1))
        self._put(row, bytes(new_row))
        # The memory the game sets aside for the group: its header and first part,
        # then its textures. Bigger contents in the old room overwrite the heap.
        at = self.rows[group.lower()] * self.pool_stride
        name = self.original_pools[at:at + 0x80].split(b"\0")[0].decode("latin-1").lower()
        if name != group.lower() + "_autopool":
            raise ValueError(f"{group}: its pool row is {name}")
        room = struct.unpack_from("<2I", self.original_pools, at + 0x80)
        self._put(self.pools + at + 0x80, struct.pack("<2I", max(room[0], begin + len(part0)), max(room[1], len(part1))))
        self._put(self.end, body)
        self.end += len(body)

    def _renamed(self, group: str, index: bytes, changes: dict[str, str]) -> bytes:
        """The group's own index with other names, which the package's index and the manifest get too."""
        records = {r["path"].upper(): r for r in self.resources(group)}
        for old, new in changes.items():
            index = rename(index, old, new)
            self.index = rename(self.index, old, new)
            path, ident = new.lower(), "RESFILE_" + new.rsplit(".", 1)[0].replace("\\", "_")
            self.renamed[records[old]["id"]] = {"id": ident, "path": path}
            records[old].update(id=ident, path=path)
        self._put(self.names[0], self.index)
        return index

    def resources(self, group: str) -> list[dict]:
        """The manifest records of one group, to be changed in place."""
        self.touched.add(next(g["id"] for g in self.manifest["groups"] if g["id"].lower() == group.lower()))
        return next(g["resources"] for g in self.manifest["groups"] if g["id"].lower() == group.lower())

    def file(self, group: str, path: str) -> bytes:
        """One file of the original package."""
        entries, _, offset, header = self.original.group(group)
        data = self.original._part(offset, u32(header, 0x18), u32(header, 0x1C) or u32(header, 0x20))
        return next(data[at:at + size] for name, _, at, size in entries if name.lower() == path.lower())

    def add(self, group: str, record: dict) -> None:
        """A new picture, or another name for a file the group has. The same id in another resolution shares its slot."""
        slot = self.new.get(record["id"])
        if slot is None:
            slot = self.new[record["id"]] = self.manifest["slots"]
            self.manifest["slots"] += 1
        self.resources(group).append({**record, "slot": slot})

    def close(self) -> None:
        """Write both manifests, the binary one and the RTON one the game reads, as a new group."""
        entries, _, offset, header = self.original.group(MANIFEST)
        name, _, at, size = next(e for e in entries if e[0].upper().endswith(".RTON"))
        self.original.f.seek(offset + self.begin + at)
        reader = rton_dump.Reader(self.original.f.read(size))
        reader.take(8)
        root = rton_dump.obj(reader)
        root["slot_count"] = self.manifest["slots"]
        mine = {g["id"]: g["resources"] for g in self.manifest["groups"]}
        for g in root["groups"]:
            if g["id"] not in self.touched:
                continue
            for r in g["resources"]:
                r.update(self.renamed.get(r["id"], {}))
            records = {r["id"]: r for r in g["resources"]}
            for new in mine[g["id"]]:
                r = records.get(new["id"])
                if r is None:
                    if "parent" in new:
                        r = {"type": "Image", "slot": new["slot"], "id": new["id"], "path": new["path"], "parent": new["parent"]}
                    else:                  # another name for a file the group has
                        r = {**next(x for x in g["resources"] if x["path"] == new["path"]), "slot": new["slot"], "id": new["id"]}
                    g["resources"].append(r)
                if new["width"]:
                    r.update(width=new["width"], height=new["height"])
                if "parent" in new:
                    r.update({k: new[k] for k in ("ax", "ay", "aw", "ah")})
                    for k in ("x", "y"):
                        r.pop(k, None)
                        if new[k] not in (0, newton.NONE):
                            r[k] = new[k]
        self.replace(MANIFEST, {self.newton[0]: newton.build(self.manifest), name: rton_write.encode(root)})
        self.f.close()
