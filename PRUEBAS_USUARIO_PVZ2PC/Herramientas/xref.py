#!/usr/bin/env python3
"""Read-only ELF32 / Thumb cross-reference helper for libPVZ2.so analysis.

Why this exists: the first-frame NULL call loads a pointer member out of a
guest-side global. Answers like "who writes that member" are cross-reference
questions, and they have to be asked of the exact binary that is loaded -- not of
a symbol-name guess. Nothing here writes to the library; the file is opened
read-only and every command only prints.

Modes:
  info                       program/section layout, load span, reloc counts
  fn <va> [n] [--arm]        disassemble n instructions from va, annotating
                             pc-relative literals that land on ASCII strings
  find <target> [--range R]  find pc-relative "ldr rX,[pc,#imm]; add rX,pc"
                             idioms whose computed value falls in [target-R,
                             target+R], plus R_ARM_RELATIVE relocations whose
                             addend equals a value in that range (GOT slot for
                             the address), plus .text words equal to an in-range
                             GOT slot (the code that loads it)
  got <slot_va> [n]          show the relocation at a GOT slot and the .text
                             sites that load that slot
  str <va>                   print the guest string at va
  dwords <va> [n]            print n dwords from va with pointer hints

Every VA printed is an ELF virtual address (what the docs call "ELF VA"); the
runtime address is so_base + VA with so_base 0x00100000 for this build.
"""

import argparse
import struct
import sys

from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM, CS_MODE_THUMB
from capstone.arm import ARM_OP_IMM, ARM_OP_MEM, ARM_OP_REG, ARM_REG_PC

PT_LOAD = 1
SHT_REL = 9
SHT_DYNSYM = 11
R_ARM_ABS32 = 2
R_ARM_GLOB_DAT = 21
R_ARM_JUMP_SLOT = 22
R_ARM_RELATIVE = 23
R_ARM_IRELATIVE = 160


class Elf32:
    def __init__(self, path):
        with open(path, "rb") as f:
            self.data = f.read()
        if self.data[:4] != b"\x7fELF" or self.data[4] != 1:
            raise SystemExit("not an ELF32 file: %s" % path)
        (self.e_type, self.e_machine, self.e_version, self.e_entry, self.e_phoff,
         self.e_shoff, self.e_flags, self.e_ehsize, self.e_phentsize,
         self.e_phnum, self.e_shentsize, self.e_shnum,
         self.e_shstrndx) = struct.unpack_from("<HHIIIIIHHHHHH", self.data, 16)

        self.loads = []
        for i in range(self.e_phnum):
            (p_type, p_offset, p_vaddr, _p_paddr, p_filesz, p_memsz, p_flags,
             p_align) = struct.unpack_from("<IIIIIIII", self.data,
                                           self.e_phoff + i * 32)
            if p_type == PT_LOAD:
                self.loads.append(dict(off=p_offset, va=p_vaddr, fsz=p_filesz,
                                       msz=p_memsz, flags=p_flags))
        self.loads.sort(key=lambda s: s["va"])

        self.symbols = []
        self.sections = []
        if self.e_shnum:
            shstr = self._shstrtab()
            for i in range(self.e_shnum):
                (name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link,
                 sh_info, sh_addralign, sh_entsize) = struct.unpack_from(
                    "<IIIIIIIIII", self.data, self.e_shoff + i * 40)
                end = self.data.find(b"\0", shstr + name)
                self.sections.append(dict(
                    name=self.data[shstr + name:end].decode("latin-1"),
                    type=sh_type, addr=sh_addr, off=sh_offset, size=sh_size,
                    link=sh_link, info=sh_info, entsize=sh_entsize))
            self._load_dynsym()

    def _load_dynsym(self):
        """st_value is the link-time VA, so a name here answers "what is this
        global" directly instead of by inference from RTTI neighbours."""
        dynsym = strtab = None
        for s in self.sections:
            if s["type"] == SHT_DYNSYM:
                dynsym = s
                strtab = self.sections[s["link"]]
        if dynsym is None or strtab is None:
            return
        n = dynsym["size"] // 16
        for i in range(n):
            st_name, st_value, st_size, st_info, st_other, st_shndx = \
                struct.unpack_from("<IIIBBH", self.data,
                                   dynsym["off"] + i * 16)
            end = self.data.find(b"\0", strtab["off"] + st_name)
            name = self.data[strtab["off"] + st_name:end].decode("latin-1")
            self.symbols.append(dict(name=name, value=st_value, size=st_size,
                                     info=st_info, shndx=st_shndx))
        self.symbols.sort(key=lambda s: s["value"])

    def _shstrtab(self):
        off = self.e_shoff + self.e_shstrndx * 40
        return struct.unpack_from("<IIIIIIIIII", self.data, off)[4]

    def section(self, name):
        for s in self.sections:
            if s["name"] == name:
                return s
        return None

    def va_to_off(self, va):
        for s in self.loads:
            if s["va"] <= va < s["va"] + s["fsz"]:
                return s["off"] + (va - s["va"])
        return None

    def read(self, va, n):
        off = self.va_to_off(va)
        if off is None or off + n > len(self.data):
            return None
        return self.data[off:off + n]

    def u32(self, va):
        b = self.read(va, 4)
        return None if b is None else struct.unpack("<I", b)[0]

    def cstr(self, va, limit=160):
        b = self.read(va, limit)
        if b is None:
            return None
        end = b.find(b"\0")
        if end < 0:
            return None
        s = b[:end]
        if len(s) < 3:
            return None
        if all(32 <= c < 127 for c in s):
            return s.decode("latin-1")
        return None

    def relocs(self):
        """(r_offset, type, value_or_addend) for every SHT_REL entry."""
        out = []
        for s in self.sections:
            if s["type"] != SHT_REL or not s["size"]:
                continue
            base = s["off"]
            for i in range(s["size"] // 8):
                r_offset, r_info = struct.unpack_from("<II", self.data,
                                                      base + i * 8)
                rtype = r_info & 0xFF
                sym = r_info >> 8
                # For REL (no addend), the addend of a RELATIVE reloc is the
                # word already present at the target.
                out.append((r_offset, rtype, sym, self.u32(r_offset)))
        return out


def disasm(elf, va, count, arm=False, annotate=True):
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM if arm else CS_MODE_THUMB)
    md.detail = True
    off = elf.va_to_off(va)
    if off is None:
        print("va 0x%08x is not file-backed" % va)
        return
    code = elf.data[off:off + count * 4 + 16]
    n = 0
    literals = {}
    for ins in md.disasm(code, va):
        note = ""
        try:
            ops = ins.operands
            # Thumb PC bias: address of the instruction + 4, low bits zeroed for
            # a 32-bit encoding.
            pc_val = (ins.address + 4) & ~3 if ins.size == 4 else ins.address + 4
            if ins.id == 0:
                pass
            if annotate and len(ops) == 2 and ops[0].type == ARM_OP_REG:
                dst = ins.reg_name(ops[0].reg)
                if (ops[1].type == ARM_OP_MEM
                        and ops[1].mem.base == ARM_REG_PC):
                    lit_va = ((ins.address + 4) & ~3) + ops[1].mem.disp
                    word = elf.u32(lit_va)
                    if word is not None:
                        literals[dst] = word
                        s = elf.cstr(word)
                        note = "  ; [0x%08x]=0x%08x%s" % (
                            lit_va, word, ('  "%s"' % s) if s else "")
                elif (ins.mnemonic.startswith("add")
                      and ops[1].type == ARM_OP_REG
                      and ops[1].reg == ARM_REG_PC):
                    base = literals.get(dst)
                    if base is not None:
                        val = base + pc_val
                        s = elf.cstr(val)
                        literals[dst] = val
                        note = "  ; =0x%08x%s" % (
                            val, ('  "%s"' % s) if s else "")
        except Exception as exc:  # capstone detail is best-effort only
            note = "  ; (detail error %s)" % exc
        print("0x%08x  %-8s %-42s%s" % (ins.address, ins.mnemonic,
                                        ins.op_str, note))
        n += 1
        if n >= count:
            break


def find_xrefs(elf, target, radius):
    lo, hi = target - radius, target + radius
    print("== pc-relative ldr/add idioms producing a value in "
          "[0x%08x,0x%08x] ==" % (lo, hi))
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
    md.detail = True
    text = elf.section(".text")
    if text is None:
        raise SystemExit("no .text")
    code = elf.data[text["off"]:text["off"] + text["size"]]
    literals = {}
    hits = 0
    for ins in md.disasm(code, text["addr"]):
        try:
            ops = ins.operands
            pc_val = (ins.address + 4) & ~3 if ins.size == 4 else ins.address + 4
            if len(ops) == 2 and ops[0].type == ARM_OP_REG:
                dst = ops[0].reg
                if ops[1].type == ARM_OP_MEM and ops[1].mem.base == ARM_REG_PC:
                    word = elf.u32(pc_val + ops[1].mem.disp)
                    if word is not None:
                        literals[dst] = word
                elif (ins.mnemonic.startswith("add")
                      and ops[1].type == ARM_OP_REG
                      and ops[1].reg == ARM_REG_PC):
                    base = literals.get(dst)
                    if base is not None:
                        val = base + pc_val
                        if lo <= val <= hi:
                            s = elf.cstr(val)
                            print("  code 0x%08x  %s %s -> 0x%08x%s"
                                  % (ins.address, ins.mnemonic, ins.op_str, val,
                                     ('  "%s"' % s) if s else ""))
                            hits += 1
        except Exception:
            continue
    if not hits:
        print("  (none)")

    print("== R_ARM_* relocations whose addend is in that range ==")
    found = 0
    for r_offset, rtype, sym, addend in elf.relocs():
        if addend is not None and lo <= addend <= hi:
            kind = {R_ARM_ABS32: "ABS32", R_ARM_GLOB_DAT: "GLOB_DAT",
                    R_ARM_JUMP_SLOT: "JUMP_SLOT", R_ARM_RELATIVE: "RELATIVE",
                    R_ARM_IRELATIVE: "IRELATIVE"}.get(rtype, str(rtype))
            print("  slot 0x%08x  %-9s -> 0x%08x (sym %d)"
                  % (r_offset, kind, addend, sym))
            found += 1
    if not found:
        print("  (none)")


def show_got(elf, slot, count):
    for r_offset, rtype, sym, addend in elf.relocs():
        if r_offset == slot:
            kind = {R_ARM_ABS32: "ABS32", R_ARM_GLOB_DAT: "GLOB_DAT",
                    R_ARM_JUMP_SLOT: "JUMP_SLOT", R_ARM_RELATIVE: "RELATIVE",
                    R_ARM_IRELATIVE: "IRELATIVE"}.get(rtype, str(rtype))
            print("slot 0x%08x: %s -> 0x%08x" % (slot, kind, addend or 0))
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
    md.detail = True
    text = elf.section(".text")
    code = elf.data[text["off"]:text["off"] + text["size"]]
    print("== .text literals pointing at the GOT slot ==")
    n = 0
    for ins in md.disasm(code, text["addr"]):
        try:
            ops = ins.operands
            pc_val = (ins.address + 4) & ~3 if ins.size == 4 else ins.address + 4
            if (len(ops) == 2 and ops[0].type == ARM_OP_REG
                    and ops[1].type == ARM_OP_MEM
                    and ops[1].mem.base == ARM_REG_PC
                    and pc_val + ops[1].mem.disp == slot):
                print("  0x%08x  %s %s" % (ins.address, ins.mnemonic,
                                           ins.op_str))
                n += 1
                if count and n >= count:
                    break
        except Exception:
            continue


def syms_in_range(elf, lo, hi):
    for s in elf.symbols:
        if lo <= s["value"] <= hi and s["name"]:
            print("0x%08x  size 0x%-6x %s" % (s["value"], s["size"],
                                               s["name"]))


def syms_by_name(elf, needle):
    for s in elf.symbols:
        if needle.lower() in s["name"].lower():
            print("0x%08x  size 0x%-6x %s" % (s["value"], s["size"],
                                               s["name"]))


def exidx_functions(elf):
    """Function start VAs from .ARM.exidx.

    Needed because a linear sweep of .text drifts as soon as it decodes a
    literal pool as code, and every pc-relative idiom after the drift is
    silently attributed to the wrong place. Restarting at each real function
    start bounds that error to the one function whose pool produced it.
    """
    sec = elf.section(".ARM.exidx")
    if sec is None:
        return []
    starts = set()
    for i in range(sec["size"] // 8):
        word = struct.unpack_from("<I", elf.data, sec["off"] + i * 8)[0]
        if word in (0, 1):
            continue
        # PREL31: signed 31-bit offset from the word's own address.
        off = word & 0x7FFFFFFF
        if off & 0x40000000:
            off -= 0x80000000
        starts.add((sec["addr"] + i * 8 + off) & 0xFFFFFFFF)
    return sorted(starts)


def scan_xrefs(elf, targets):
    """Report pc-relative references to any address in the target ranges.

    targets is a list of (lo, hi, label). Also reports the code that loads a
    GOT slot whose relocation points into one of those ranges, because taking
    the ADDRESS of a global (what a writer that passes it on needs) goes through
    the GOT while a plain member access is PC-relative.
    """
    import bisect
    text = elf.section(".text")
    starts = exidx_functions(elf)
    if not starts:
        raise SystemExit("no .ARM.exidx function starts")
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
    md.detail = True
    end_of_text = text["addr"] + text["size"]

    got_slots = {}
    for r_offset, rtype, _sym, addend in elf.relocs():
        if addend is None or rtype not in (R_ARM_RELATIVE, R_ARM_ABS32):
            continue
        for lo, hi, label in targets:
            if lo <= addend <= hi:
                got_slots[r_offset] = (addend, label)

    direct = 0
    viagot = 0
    for idx, fstart in enumerate(starts):
        fend = starts[idx + 1] if idx + 1 < len(starts) else end_of_text
        off = elf.va_to_off(fstart)
        if off is None:
            continue
        size = min(fend, end_of_text) - fstart
        if size <= 0 or size > 0x8000:
            size = min(0x8000, end_of_text - fstart)
        code = elf.data[off:off + size]
        literals = {}
        for ins in md.disasm(code, fstart):
            if ins.address >= fend:
                break
            try:
                ops = ins.operands
                pc_val = ins.address + 4
                if len(ops) == 2 and ops[0].type == ARM_OP_REG:
                    dst = ops[0].reg
                    if ops[1].type == ARM_OP_MEM and ops[1].mem.base == ARM_REG_PC:
                        lit = ((ins.address + 4) & ~3) + ops[1].mem.disp
                        word = elf.u32(lit)
                        if word is not None:
                            literals[dst] = word
                            hit = got_slots.get(lit)
                            if hit is not None:
                                print("  GOT-LOAD   fn 0x%08x  0x%08x  %s %s"
                                      "  (slot 0x%08x -> 0x%08x %s)"
                                      % (fstart, ins.address, ins.mnemonic,
                                         ins.op_str, lit, hit[0], hit[1]))
                                viagot += 1
                    elif (ins.mnemonic.startswith("add")
                          and ops[1].type == ARM_OP_REG
                          and ops[1].reg == ARM_REG_PC):
                        base = literals.get(dst)
                        if base is not None:
                            val = (base + pc_val) & 0xFFFFFFFF
                            for lo, hi, label in targets:
                                if lo <= val <= hi:
                                    print("  DIRECT     fn 0x%08x  0x%08x  "
                                          "%s %s  -> 0x%08x  %s"
                                          % (fstart, ins.address,
                                             ins.mnemonic, ins.op_str, val,
                                             label))
                                    direct += 1
            except Exception:
                continue
    print("  %d direct, %d through GOT" % (direct, viagot))


def parse_specs(text):
    targets = []
    for spec in (text or "").split(","):
        if not spec:
            continue
        parts = spec.split(":")
        lo = int(parts[0], 0)
        hi = int(parts[1], 0) if len(parts) > 1 else lo
        label = parts[2] if len(parts) > 2 else ""
        targets.append((lo, hi, label))
    return targets


def scan_stores(elf, targets):
    """Report every load/store whose effective address lands in a range.

    A compiler that keeps several .bss globals adjacent materialises ONE anchor
    and addresses the rest as base+offset, so matching only the literal anchor
    would miss every access except the one that used it directly. Hence the
    light constant propagation: ldr literal + add pc gives the anchor, then mov
    and add carry it into other registers. Written registers invalidate their
    constant, except the one this instruction deliberately defined.
    """
    text = elf.section(".text")
    starts = exidx_functions(elf)
    if not starts:
        raise SystemExit("no .ARM.exidx function starts")
    end_of_text = text["addr"] + text["size"]
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
    md.detail = True
    hits = 0

    def report(kind, fstart, ins, addr, label):
        nonlocal hits
        print("  %-5s fn 0x%08x  0x%08x  %-7s %-34s -> 0x%08x  %s"
              % (kind, fstart, ins.address, ins.mnemonic, ins.op_str,
                 addr, label))
        hits += 1

    def in_targets(addr):
        for lo, hi, label in targets:
            if lo <= addr <= hi:
                return label
        return None

    for idx, fstart in enumerate(starts):
        fend = starts[idx + 1] if idx + 1 < len(starts) else end_of_text
        off = elf.va_to_off(fstart)
        if off is None:
            continue
        size = min(fend, end_of_text) - fstart
        if size <= 0 or size > 0x8000:
            size = min(0x8000, end_of_text - fstart)
        const = {}
        pending = {}
        for ins in md.disasm(elf.data[off:off + size], fstart):
            if ins.address >= fend:
                break
            defined = None
            try:
                ops = ins.operands
                pc_val = ins.address + 4
                mn = ins.mnemonic
                if (len(ops) == 2 and ops[0].type == ARM_OP_REG
                        and ops[1].type == ARM_OP_MEM
                        and ops[1].mem.base == ARM_REG_PC):
                    # A pc-relative literal: an addend for the add-pc idiom, or
                    # a GOT/pointer word we do not resolve further.
                    pending[ops[0].reg] = elf.u32(((ins.address + 4) & ~3)
                                                  + ops[1].mem.disp)
                    defined = ops[0].reg
                elif len(ops) == 2 and ops[0].type == ARM_OP_REG:
                    d = ops[0].reg
                    if ops[1].type == ARM_OP_REG and ops[1].reg == ARM_REG_PC:
                        base = pending.get(d)
                        if base is not None and mn.startswith("add"):
                            addr = (base + pc_val) & 0xFFFFFFFF
                            const[d] = addr
                            label = in_targets(addr)
                            if label:
                                report("BASE", fstart, ins, addr, label)
                            defined = d
                    elif ops[1].type == ARM_OP_IMM:
                        if mn.startswith("mov"):
                            const[d] = ops[1].imm & 0xFFFFFFFF
                        elif mn.startswith("add") and d in const:
                            const[d] = (const[d] + ops[1].imm) & 0xFFFFFFFF
                        elif mn.startswith("sub") and d in const:
                            const[d] = (const[d] - ops[1].imm) & 0xFFFFFFFF
                        defined = d
                    elif ops[1].type == ARM_OP_REG and ops[1].reg in const:
                        if mn.startswith(("mov", "add")):
                            const[d] = const[ops[1].reg]
                            defined = d
                    elif ops[1].type == ARM_OP_MEM:
                        base = const.get(ops[1].mem.base)
                        if base is not None:
                            addr = (base + ops[1].mem.disp) & 0xFFFFFFFF
                            label = in_targets(addr)
                            if label:
                                kind = ("LOAD" if mn.startswith("ldr")
                                        else "STORE" if mn.startswith("str")
                                        else mn)
                                report(kind, fstart, ins, addr, label)
            except Exception:
                pass
            # Invalidate whatever else the instruction wrote.
            try:
                for r in ins.regs_access()[1]:
                    if r != defined:
                        const.pop(r, None)
                        pending.pop(r, None)
                        if r in const:
                            del const[r]
            except Exception:
                pass
    print("  %d hits" % hits)


def find_callers(elf, targets):
    """Every b/b.w/bl/blx whose immediate target is one of the given VAs.

    Searched as raw halfwords at every 2-byte offset rather than by walking
    instructions: a linear walk drifts as soon as it decodes a literal pool as
    code, and then it silently stops seeing real branches for the rest of the
    function. A Thumb-2 32-bit branch is unmistakable from its first halfword,
    so this finds every one of them regardless of surroundings -- and a tail
    branch matters as much as a call, because a tail-called function is entered
    the same way.
    """
    import bisect
    text = elf.section(".text")
    starts = exidx_functions(elf)
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
    md.detail = True
    wanted = {t & ~1 for t in targets}
    base, off0, size = text["addr"], text["off"], text["size"]
    hits = 0
    for i in range(0, size - 4, 2):
        hw1 = struct.unpack_from("<H", elf.data, off0 + i)[0]
        if not 0xF000 <= hw1 <= 0xF7FF:
            continue
        ins = next(md.disasm(elf.data[off0 + i:off0 + i + 4], base + i), None)
        if ins is None or ins.mnemonic not in ("bl", "blx", "b", "b.w"):
            continue
        ops = ins.operands
        if not ops or ops[0].type != ARM_OP_IMM:
            continue
        tgt = ops[0].imm & ~1
        if tgt not in wanted:
            continue
        j = bisect.bisect_right(starts, ins.address) - 1
        container = starts[j] if j >= 0 else 0
        print("  %-4s at 0x%08x (in fn 0x%08x) -> 0x%08x"
              % (ins.mnemonic, ins.address, container, ops[0].imm))
        hits += 1
    print("  %d branch sites" % hits)


def fn_strings(elf, fstart):
    """Every readable string a function points at, in address order.

    Identity by string beats identity by guess: a function that references
    "resources.xml" and "assets/" is a resource/file subsystem, and that is
    what tells the global apart from a same-shaped neighbour.
    """
    text = elf.section(".text")
    starts = exidx_functions(elf)
    import bisect
    j = bisect.bisect_right(starts, fstart) - 1
    fend = starts[j + 1] if j + 1 < len(starts) else text["addr"] + text["size"]
    off = elf.va_to_off(fstart)
    if off is None:
        print("not file-backed")
        return
    size = min(fend, text["addr"] + text["size"]) - fstart
    if size <= 0 or size > 0x10000:
        size = min(0x10000, text["addr"] + text["size"] - fstart)
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
    md.detail = True
    literals = {}
    seen = set()
    print("fn 0x%08x .. 0x%08x" % (fstart, fend))
    for ins in md.disasm(elf.data[off:off + size], fstart):
        if ins.address >= fend:
            break
        try:
            ops = ins.operands
            if len(ops) != 2 or ops[0].type != ARM_OP_REG:
                continue
            d = ins.reg_name(ops[0].reg)
            if ops[1].type == ARM_OP_MEM and ops[1].mem.base == ARM_REG_PC:
                literals[d] = elf.u32(((ins.address + 4) & ~3)
                                      + ops[1].mem.disp)
            elif (ops[1].type == ARM_OP_REG and ops[1].reg == ARM_REG_PC
                  and ins.mnemonic.startswith("add")):
                base = literals.get(d)
                if base is None:
                    continue
                val = (base + ins.address + 4) & 0xFFFFFFFF
                s = elf.cstr(val)
                if s and (val, s) not in seen:
                    seen.add((val, s))
                    print("  0x%08x  %s" % (val, s))
        except Exception:
            continue


def dump_dwords(elf, va, n):
    for i in range(n):
        a = va + i * 4
        v = elf.u32(a)
        if v is None:
            print("0x%08x  <unmapped>" % a)
            continue
        note = ""
        s = elf.cstr(v)
        if s:
            note = '  -> "%s"' % s
        elif 0x00100000 <= v < elf.loads[-1]["va"] + elf.loads[-1]["msz"]:
            note = "  -> guest address"
        print("0x%08x  %08x%s" % (a, v, note))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("elf")
    ap.add_argument("mode", choices=["info", "fn", "find", "got", "str",
                                     "dwords", "sym", "name", "scan",
                                     "stores", "callers", "strs"])
    ap.add_argument("arg", nargs="?", default=None)
    ap.add_argument("extra", nargs="?", default=None)
    ap.add_argument("--arm", action="store_true")
    ap.add_argument("--range", type=lambda x: int(x, 0), default=0x40)
    args = ap.parse_args()

    elf = Elf32(args.elf)

    def num(text, default=0):
        return default if text is None else int(text, 0)
    if args.mode == "info":
        print("machine %d  type %d  entry 0x%08x  phnum %d  shnum %d"
              % (elf.e_machine, elf.e_type, elf.e_entry, elf.e_phnum,
                 elf.e_shnum))
        for s in elf.loads:
            print("  LOAD va 0x%08x off 0x%08x filesz 0x%08x memsz 0x%08x "
                  "flags %d" % (s["va"], s["off"], s["fsz"], s["msz"],
                                s["flags"]))
        for s in elf.sections:
            if s["addr"] and s["size"]:
                print("  %-20s va 0x%08x off 0x%08x size 0x%08x type %d"
                      % (s["name"], s["addr"], s["off"], s["size"], s["type"]))
        counts = {}
        for _o, t, _s, _a in elf.relocs():
            counts[t] = counts.get(t, 0) + 1
        print("  relocs by type: %s" % counts)
    elif args.mode == "fn":
        disasm(elf, num(args.arg), num(args.extra, 60), arm=args.arm)
    elif args.mode == "find":
        find_xrefs(elf, num(args.arg), args.range)
    elif args.mode == "got":
        show_got(elf, num(args.arg), num(args.extra, 40))
    elif args.mode == "str":
        print(elf.cstr(num(args.arg)))
    elif args.mode == "dwords":
        dump_dwords(elf, num(args.arg), num(args.extra, 16))
    elif args.mode == "sym":
        syms_in_range(elf, num(args.arg), num(args.extra))
    elif args.mode == "name":
        syms_by_name(elf, args.arg)
    elif args.mode == "scan":
        # Each arg is lo:hi:label, so one pass answers every question at once.
        targets = parse_specs(args.arg)
        scan_xrefs(elf, targets)
    elif args.mode == "stores":
        scan_stores(elf, parse_specs(args.arg))
    elif args.mode == "strs":
        fn_strings(elf, num(args.arg))
    elif args.mode == "callers":
        find_callers(elf, [int(s, 0) for s in (args.arg or "").split(",") if s])


if __name__ == "__main__":
    sys.exit(main())
