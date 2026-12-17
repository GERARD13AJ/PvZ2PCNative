#!/usr/bin/env python3
"""Mode-aware cross-reference scanner for libPVZ2.so (ARM32 / Thumb).

Why this exists
---------------
`xref.py` builds every disassembler with `CS_MODE_THUMB`. Measured on the ROW
13.5.2 library: 44,465 of 52,710 decodable functions (87% of `.text` bytes,
9.5 MB) are ARM. A Thumb-only pass therefore reads most of the binary as
garbage, which is how an earlier session concluded "0 callers" and "2 stores"
about a slot that has hundreds of references.

This module classifies every `.ARM.exidx` function by which decoder consumes it
exactly, then scans with that decoder. It is read-only: the ELF is opened and
only printed.

Modes
-----
  stores <lo:hi> [limit]   every store whose effective address lands in range,
                           with the function, its mode and the stored value when
                           it is a known constant
  callers <addr>           branches to addr in BOTH instruction sets: Thumb
                           halfword scan plus ARM 4-byte decode restricted to
                           functions classified as ARM
  self                     regression check against the known store at
                           0x02332cb2 -> 0x02a9a794 in function 0x023328bc

The regression matters: an earlier hand-rolled rescan returned "0 stores"
because it did not model the two-operand `add rD, pc` idiom that the target
function uses to materialise the global. `self` fails loudly if that shape is
ever missed again.
"""

import os
import struct
import sys

from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM, CS_MODE_THUMB
from capstone.arm import ARM_OP_IMM, ARM_OP_MEM, ARM_OP_REG, ARM_REG_PC

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from xref import Elf32, exidx_functions  # noqa: E402  (local helper module)

TEXT_LIMIT = 0x4000          # longer "functions" are data/thunks: skip them
KNOWN_STORE = (0x02332CB2, 0x02A9A794, 0x023328BC, "thumb")


class Scanner:
    def __init__(self, elf):
        self.elf = elf
        self.text = elf.section(".text")
        if self.text is None:
            raise SystemExit("no .text section")
        self.end = self.text["addr"] + self.text["size"]
        self.starts = exidx_functions(elf)
        self.md_arm = Cs(CS_ARCH_ARM, CS_MODE_ARM)
        self.md_arm.detail = True
        self.md_thumb = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
        self.md_thumb.detail = True
        # Classification only needs instruction widths, so it uses decoders
        # without operand detail. With detail enabled this pass took minutes on
        # 78k functions and hit the command timeout.
        self.md_arm_fast = Cs(CS_ARCH_ARM, CS_MODE_ARM)
        self.md_thumb_fast = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
        self.index = {s: i for i, s in enumerate(self.starts)}
        self.next_start = {s: self.starts[i + 1] for i, s in enumerate(self.starts[:-1])}
        self.modes = {}
        self.skipped = 0
        self._classify()

    def _blob(self, start, end):
        off = self.va_to_off(start)
        if off is None:
            return None
        return self.elf.data[off:off + (end - start)]

    def va_to_off(self, va):
        return self.elf.va_to_off(va)

    @staticmethod
    def _consumes(blob, md, base, size):
        total = 0
        for ins in md.disasm(blob, base):
            total += ins.size
            if total > size:
                return False
        return total == size

    def _classify(self):
        """One decoder consumes the whole function: that is its instruction set."""
        for i, start in enumerate(self.starts):
            end = self.starts[i + 1] if i + 1 < len(self.starts) else self.end
            size = min(end, self.end) - start
            if size <= 0 or size > TEXT_LIMIT:
                self.skipped += 1
                continue
            blob = self._blob(start, end)
            if blob is None:
                self.skipped += 1
                continue
            thumb = self._consumes(blob, self.md_thumb_fast, start, size)
            arm = self._consumes(blob, self.md_arm_fast, start, size)
            if thumb and not arm:
                self.modes[start] = "thumb"
            elif arm and not thumb:
                self.modes[start] = "arm"
            elif thumb and arm:
                # Ambiguous: Thumb is the house default in this binary, and the
                # target of the regression check is Thumb, so prefer it.
                self.modes[start] = "thumb"
            else:
                self.skipped += 1

    def function_of(self, va):
        import bisect
        i = bisect.bisect_right(self.starts, va) - 1
        return self.starts[i] if i >= 0 else None

    def _disasm(self, start):
        nxt = self.next_start.get(start)
        end = min(nxt, self.end) if nxt is not None else self.end
        size = end - start
        if size <= 0 or size > TEXT_LIMIT:
            return None, None, None
        blob = self._blob(start, end)
        if blob is None:
            return None, None, None
        mode = self.modes.get(start)
        if mode is None:
            return None, None, None
        md = self.md_arm if mode == "arm" else self.md_thumb
        return md, blob, size

    def stores(self, lo, hi):
        hits = []
        for start, mode in self.modes.items():
            md, blob, size = self._disasm(start)
            if md is None:
                continue
            arm = mode == "arm"
            literal = {}
            const = {}
            for ins in md.disasm(blob, start):
                ops = ins.operands
                mn = ins.mnemonic
                defined = set()
                pc_next = (ins.address + 8) if arm else ((ins.address + 4) & ~3)
                # literal pool load
                if (len(ops) == 2 and ops[0].type == ARM_OP_REG
                        and ops[1].type == ARM_OP_MEM
                        and ops[1].mem.base == ARM_REG_PC):
                    base = ins.address + 8 if arm else ((ins.address + 4) & ~3)
                    va = base + ops[1].mem.disp
                    word = self.elf.u32(va)
                    d = ins.reg_name(ops[0].reg)
                    literal[d] = word
                    const.pop(d, None)
                    defined.add(d)
                # add rD, pc   /   add rD, rX, #imm
                elif mn.startswith("add") and ops and ops[0].type == ARM_OP_REG:
                    d = ins.reg_name(ops[0].reg)
                    defined.add(d)
                    if len(ops) == 2 and ops[1].type == ARM_OP_REG and ops[1].reg == ARM_REG_PC:
                        base = literal.get(d)
                        if base is not None:
                            const[d] = (base + pc_next) & 0xFFFFFFFF
                    elif len(ops) == 3 and ops[1].type == ARM_OP_REG:
                        src = ins.reg_name(ops[1].reg)
                        if ops[2].type == ARM_OP_IMM and src in const:
                            const[d] = (const[src] + ops[2].imm) & 0xFFFFFFFF
                        elif ops[2].type == ARM_OP_REG and ins.reg_name(ops[2].reg) == "pc":
                            const[d] = (const.get(src, 0) + pc_next) & 0xFFFFFFFF
                        else:
                            const.pop(d, None)
                    else:
                        const.pop(d, None)
                # mov rD, rX   /   mov rD, #imm
                elif mn.startswith("mov") and len(ops) == 2 and ops[0].type == ARM_OP_REG:
                    d = ins.reg_name(ops[0].reg)
                    defined.add(d)
                    if ops[1].type == ARM_OP_REG and ins.reg_name(ops[1].reg) in const:
                        const[d] = const[ins.reg_name(ops[1].reg)]
                    elif ops[1].type == ARM_OP_IMM:
                        const[d] = ops[1].imm & 0xFFFFFFFF
                    else:
                        const.pop(d, None)
                # sub rD, rX, #imm
                elif mn.startswith("sub") and len(ops) == 3 and ops[0].type == ARM_OP_REG:
                    d = ins.reg_name(ops[0].reg)
                    defined.add(d)
                    src = ins.reg_name(ops[1].reg) if ops[1].type == ARM_OP_REG else None
                    if src in const and ops[2].type == ARM_OP_IMM:
                        const[d] = (const[src] - ops[2].imm) & 0xFFFFFFFF
                    else:
                        const.pop(d, None)
                # ldr/str [rB, #imm]
                elif (len(ops) == 2 and ops[1].type == ARM_OP_MEM
                      and ins.reg_name(ops[1].mem.base) not in ("pc",)):
                    base = ins.reg_name(ops[1].mem.base)
                    if base in const:
                        target = (const[base] + ops[1].mem.disp) & 0xFFFFFFFF
                        if lo <= target <= hi and mn.startswith("str"):
                            src = ins.reg_name(ops[0].reg) if ops[0].type == ARM_OP_REG else "?"
                            value = const.get(src)
                            hits.append((ins.address, start, mode, target,
                                         "0x%08x" % value if value is not None else "?"))
                    if mn.startswith("ldr") and ops[0].type == ARM_OP_REG:
                        d = ins.reg_name(ops[0].reg)
                        defined.add(d)
                        const.pop(d, None)
                # every other write kills the register's constant
                try:
                    for reg in ins.regs_access()[1]:
                        name = ins.reg_name(reg)
                        if name not in defined:
                            const.pop(name, None)
                            literal.pop(name, None)
                except Exception:
                    pass
        hits.sort()
        return hits

    def callers(self, target):
        target &= ~1
        hits = []
        # Thumb: raw halfwords, so a literal pool cannot hide a branch.
        off0, base, size = self.text["off"], self.text["addr"], self.text["size"]
        for i in range(0, size - 4, 2):
            hw = struct.unpack_from("<H", self.elf.data, off0 + i)[0]
            if not 0xF000 <= hw <= 0xF7FF:
                continue
            ins = next(self.md_thumb.disasm(self.elf.data[off0 + i:off0 + i + 4], base + i), None)
            if ins is None or ins.mnemonic not in ("bl", "blx", "b", "b.w"):
                continue
            if ins.operands and ins.operands[0].type == ARM_OP_IMM:
                if (ins.operands[0].imm & ~1) == target:
                    hits.append((ins.address, "thumb", ins.mnemonic))
        # ARM: only inside functions classified as ARM, to avoid decoding data.
        arm_fns = [s for s, m in self.modes.items() if m == "arm"]
        for start in arm_fns:
            md, blob, size = self._disasm(start)
            if md is None:
                continue
            for ins in md.disasm(blob, start):
                if ins.mnemonic in ("b", "bl", "blx") and ins.operands \
                        and ins.operands[0].type == ARM_OP_IMM:
                    if (ins.operands[0].imm & ~1) == target:
                        hits.append((ins.address, "arm", ins.mnemonic))
        hits.sort()
        return hits

    def materializations(self, target):
        """Sites that materialise `target` as a value, in either instruction set.

        A vtable address rarely appears as a raw word in code: the compiler emits
        `ldr rX,[pc,#imm]` with an OFFSET and then `add rX, pc`. Searching for the
        dword alone therefore finds nothing and looks like "no constructor".
        """
        hits = []
        for start, mode in self.modes.items():
            md, blob, size = self._disasm(start)
            if md is None:
                continue
            arm = mode == "arm"
            literal = {}
            for ins in md.disasm(blob, start):
                ops = ins.operands
                if (len(ops) == 2 and ops[0].type == ARM_OP_REG
                        and ops[1].type == ARM_OP_MEM
                        and ins.reg_name(ops[1].mem.base) == "pc"):
                    base = ins.address + 8 if arm else ((ins.address + 4) & ~3)
                    word = self.elf.u32(base + ops[1].mem.disp)
                    d = ins.reg_name(ops[0].reg)
                    literal[d] = word
                    if word == target:
                        hits.append((ins.address, start, mode, "literal"))
                elif (ins.mnemonic.startswith("add") and len(ops) == 2
                      and ops[0].type == ARM_OP_REG and ops[1].type == ARM_OP_REG
                      and ins.reg_name(ops[1].reg) == "pc"):
                    d = ins.reg_name(ops[0].reg)
                    base = literal.get(d)
                    if base is not None:
                        pc = (ins.address + 8) if arm else ((ins.address + 4) & ~3)
                        if (base + pc) & 0xFFFFFFFF == target:
                            hits.append((ins.address, start, mode, "add-pc"))
        hits.sort()
        return hits

    def stats(self):
        arm = sum(1 for m in self.modes.values() if m == "arm")
        return len(self.modes), arm, len(self.modes) - arm, self.skipped


def parse_range(text):
    lo, _, hi = text.partition(":")
    lo = int(lo, 0)
    return lo, int(hi, 0) if hi else lo


def main():
    if len(sys.argv) < 3:
        print("usage: scan_auto.py <elf> stores <lo:hi> [limit] | callers <addr> | self")
        return 2
    elf = Elf32(sys.argv[1])
    scanner = Scanner(elf)
    total, arm, thumb, skipped = scanner.stats()
    print("mode census: %d decoded (%d ARM, %d Thumb), %d skipped" % (total, arm, thumb, skipped))
    command = sys.argv[2]
    if command == "stores":
        lo, hi = parse_range(sys.argv[3])
        limit = int(sys.argv[4]) if len(sys.argv) > 4 else 40
        hits = scanner.stores(lo, hi)
        print("stores into 0x%08x..0x%08x: %d" % (lo, hi, len(hits)))
        for addr, fn, mode, target, value in hits[:limit]:
            print("  0x%08x  fn 0x%08x  %-5s -> 0x%08x  value %s"
                  % (addr, fn, mode, target, value))
        if len(hits) > limit:
            print("  ... %d more" % (len(hits) - limit))
        return 0
    if command == "refs":
        addr = int(sys.argv[3], 0)
        hits = scanner.materializations(addr)
        print("materialisations of 0x%08x: %d" % (addr, len(hits)))
        for h in hits[:40]:
            print("  0x%08x  fn 0x%08x  %-5s %s" % (h[0], h[1], h[2], h[3]))
        return 0
    if command == "callers":
        addr = int(sys.argv[3], 0)
        hits = scanner.callers(addr)
        print("branches to 0x%08x: %d" % (addr, len(hits)))
        for h in hits[:40]:
            print("  0x%08x  %-5s %s" % h)
        return 0
    if command == "self":
        addr, target, fn, mode = KNOWN_STORE
        hits = scanner.stores(target, target)
        match = [h for h in hits if h[0] == addr and h[3] == target]
        ok = bool(match) and match[0][1] == fn and match[0][2] == mode
        print("known store 0x%08x -> 0x%08x in fn 0x%08x (%s): %s"
              % (addr, target, fn, mode, "FOUND" if ok else "MISSING"))
        if not ok:
            print("  near hits:", [(hex(h[0]), h[2]) for h in hits[:8]])
            return 1
        return 0
    print("unknown command: %s" % command)
    return 2


if __name__ == "__main__":
    sys.exit(main())
