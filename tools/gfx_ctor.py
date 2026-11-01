"""Tables GfxEngine.dll's static constructors build (for make_exedata.py).

The landscape transition table:

The GfxEngine's static constructor 0x18C27ED0 fills a 39 x 39 table of
{u8 uv row, u8 uv column, u8 texture page, u8 parity mask} at object
+0x80 (0x18C76C18) with 424 single byte stores whose indices come
from the class pairs at 0x18C3386C... This module runs that store
sequence on the user's own DLL with a minimal interpreter of the integer
instructions it uses (mov, movzx, lea, add, sub, and, or, xor, shl, shr,
sar, imul) and stops at the first instruction outside that set, which is
where the light table loop begins. Anything unexpected is an error.

The minimap colours: the constructor 0x18C11320 of the minimap object
(0x18C665C8, made by 0x18C10910) stores 256 x {u8 r, g, b} at +0x200 byte
by byte (types it leaves out stay 0) before it packs them into 16 bits.
"""

import struct

CTOR = 0x18C27ED0
STORES = 0x18C27EEF        # after "rep stos" cleared the table
OBJECT = 0x18C76B98
TABLE, TABLE_SIZE = 0x80, 0x5F1 * 4
ESP, ESI = 4, 6
STACK = 0x7FFF0000
EAX, ECX = 0, 1

MINIMAP_CTOR = 0x18C11320
MINIMAP_STORES = 0x18C11326    # after push ebx/esi/edi
MINIMAP_STOP = 0x18C1169A      # mov ecx,eax: the 16-bit packing loop
MINIMAP_OBJECT = 0x18C665C8
MINIMAP_TABLE = 0x200


class Unsupported(Exception):
    pass


def transition_table(pe):
    base = pe.OPTIONAL_HEADER.ImageBase
    image = pe.get_memory_mapped_image()
    code = image[CTOR - base:CTOR - base + 0x20]
    # sub esp,0x50; push ebx/ebp/esi/edi; mov esi,ecx; call 0x18C27D30;
    # mov ecx,0x5F1; xor eax,eax; lea edi,[esi+0x80]; xor edx,edx; rep stos
    if code[:6] != bytes.fromhex("83ec50535556") or image[STORES - base - 2:STORES - base] != b"\xf3\xab":
        raise ValueError("GfxEngine.dll: unexpected landscape table constructor")
    table, pc, stores = _replay(image, base, STORES, None, OBJECT, TABLE, TABLE_SIZE, ESI)
    if pc != 0x18C2B7B1 or stores < 400:
        raise ValueError(f"GfxEngine.dll: the landscape table constructor stopped after {stores} stores at {pc:#x}")
    return table


def minimap_colours(pe):
    base = pe.OPTIONAL_HEADER.ImageBase
    image = pe.get_memory_mapped_image()
    # sub esp,8; push ebx/esi/edi; mov eax,ecx ... mov ecx,eax; mov edi,0x100
    if (image[MINIMAP_CTOR - base:MINIMAP_STORES - base] != bytes.fromhex("83ec08535657")
            or image[MINIMAP_STOP - base:MINIMAP_STOP - base + 7] != bytes.fromhex("8bc8bf00010000")):
        raise ValueError("GfxEngine.dll: unexpected minimap colour constructor")
    table, pc, stores = _replay(image, base, MINIMAP_STORES, MINIMAP_STOP, MINIMAP_OBJECT, MINIMAP_TABLE,
                                0x300, ECX)
    if pc != MINIMAP_STOP or stores < 100:
        raise ValueError(f"GfxEngine.dll: the minimap colour constructor stopped after {stores} stores at {pc:#x}")
    return table


def _replay(image, base, start, stop, obj, table_off, table_size, this):
    """Runs the byte stores from start (to stop or the first unsupported
    instruction) with `this` holding obj; returns (table, pc, stores).
    16-bit stores into obj outside the table are skipped."""
    table = bytearray(table_size)
    regs = [0] * 8
    regs[this], regs[ESP] = obj, STACK
    pc = start
    stores = 0
    stack = {}

    def u8(at):
        return image[at - base]

    def u32(at):
        return struct.unpack_from("<I", image, at - base)[0]

    def modrm(at):
        """(mod, reg, address or ("reg", n), next)"""
        byte = u8(at)
        mod, reg, rm = byte >> 6, (byte >> 3) & 7, byte & 7
        at += 1
        if mod == 3:
            return reg, ("reg", rm), at
        if rm == 4:
            sib = u8(at)
            at += 1
            scale, index, sbase = 1 << (sib >> 6), (sib >> 3) & 7, sib & 7
            address = 0 if index == 4 else regs[index] * scale
            if sbase == 5 and mod == 0:
                address += u32(at)
                at += 4
            else:
                address += regs[sbase]
        elif rm == 5 and mod == 0:
            address = u32(at)
            at += 4
        else:
            address = regs[rm]
        if mod == 1:
            address += struct.unpack_from("<b", image, at - base)[0]
            at += 1
        elif mod == 2:
            address += u32(at)
            at += 4
        return reg, address & 0xFFFFFFFF, at

    def get8(reg):
        return (regs[reg & 3] >> (8 if reg & 4 else 0)) & 0xFF

    def set8(reg, value):
        shift = 8 if reg & 4 else 0
        regs[reg & 3] = (regs[reg & 3] & ~(0xFF << shift)) | ((value & 0xFF) << shift)

    def load(operand, size):
        if isinstance(operand, tuple):
            return get8(operand[1]) if size == 1 else regs[operand[1]]
        if STACK - 0x1000 <= operand < STACK + 0x1000:
            return stack.get(operand, 0) & (0xFF if size == 1 else 0xFFFFFFFF)
        if obj <= operand < obj + 0x10000:
            raise Unsupported(f"read of {operand:#x}")
        return u8(operand) if size == 1 else u32(operand)

    def store(operand, size, value):
        nonlocal stores
        if isinstance(operand, tuple):
            if size == 1:
                set8(operand[1], value)
            else:
                regs[operand[1]] = value & 0xFFFFFFFF
            return
        if STACK - 0x1000 <= operand < STACK + 0x1000:
            stack[operand] = value     # the light loop's counters
            return
        offset = operand - obj - table_off
        if size == 2 and obj <= operand < obj + table_off:
            return                     # the packed 16-bit colours
        if size != 1 or not 0 <= offset < table_size:
            raise Unsupported(f"store to {operand:#x}")
        table[offset] = value & 0xFF
        stores += 1

    def alu(kind, a, b, size):
        mask = 0xFF if size == 1 else 0xFFFFFFFF
        return {0: a + b, 1: a | b, 4: a & b, 5: a - b, 6: a ^ b}[kind] & mask

    while pc != stop:
        op = u8(pc)
        if op in (0x88, 0x89, 0x8A, 0x8B):
            size = 1 if op in (0x88, 0x8A) else 4
            reg, operand, pc = modrm(pc + 1)
            if op in (0x88, 0x89):
                store(operand, size, get8(reg) if size == 1 else regs[reg])
            elif size == 1:
                set8(reg, load(operand, 1))
            else:
                regs[reg] = load(operand, 4)
        elif op == 0x66 and u8(pc + 1) == 0x89:
            reg, operand, pc = modrm(pc + 2)
            store(operand, 2, regs[reg] & 0xFFFF)
        elif op == 0x8D:
            reg, operand, pc = modrm(pc + 1)
            regs[reg] = operand
        elif op == 0xA0:
            set8(0, u8(u32(pc + 1)))
            pc += 5
        elif op == 0xA1:
            regs[0] = u32(u32(pc + 1))
            pc += 5
        elif 0xB0 <= op <= 0xB7:
            set8(op - 0xB0, u8(pc + 1))
            pc += 2
        elif 0xB8 <= op <= 0xBF:
            regs[op - 0xB8] = u32(pc + 1)
            pc += 5
        elif op in (0xC6, 0xC7):
            reg, operand, pc = modrm(pc + 1)
            if op == 0xC6:
                store(operand, 1, u8(pc))
                pc += 1
            else:
                store(operand, 4, u32(pc))
                pc += 4
        elif op == 0x0F and u8(pc + 1) in (0xB6, 0xAF):
            second = u8(pc + 1)
            reg, operand, pc = modrm(pc + 2)
            if second == 0xB6:
                regs[reg] = load(operand, 1)
            else:
                regs[reg] = (regs[reg] * load(operand, 4)) & 0xFFFFFFFF
        elif op < 0x40 and (op & 7) < 6 and (op >> 3) in (0, 1, 4, 5, 6):
            kind, form = op >> 3, op & 7
            if form < 4:
                size = 1 if form in (0, 2) else 4
                reg, operand, pc = modrm(pc + 1)
                rvalue = get8(reg) if size == 1 else regs[reg]
                if form < 2:
                    store(operand, size, alu(kind, load(operand, size), rvalue, size))
                elif size == 1:
                    set8(reg, alu(kind, rvalue, load(operand, 1), 1))
                else:
                    regs[reg] = alu(kind, rvalue, load(operand, 4), 4)
            elif form == 4:
                set8(0, alu(kind, get8(0), u8(pc + 1), 1))
                pc += 2
            else:
                regs[0] = alu(kind, regs[0], u32(pc + 1), 4)
                pc += 5
        elif op in (0x80, 0x81, 0x83):
            kind_reg, operand, pc = modrm(pc + 1)
            size = 1 if op == 0x80 else 4
            if op == 0x81:
                value = u32(pc)
                pc += 4
            else:
                value = u8(pc)
                pc += 1
                if op == 0x83:
                    value = struct.unpack("<i", struct.pack("<b", value - 256 if value > 127 else value))[0] & 0xFFFFFFFF
            if kind_reg not in (0, 1, 4, 5, 6):
                raise Unsupported(f"group 1 /{kind_reg} at {pc:#x}")
            store(operand, size, alu(kind_reg, load(operand, size), value, size))
        elif op in (0xC1, 0xD1):
            kind_reg, operand, pc = modrm(pc + 1)
            if op == 0xC1:
                count = u8(pc) & 31
                pc += 1
            else:
                count = 1
            value = load(operand, 4)
            if kind_reg == 4:
                value = (value << count) & 0xFFFFFFFF
            elif kind_reg == 5:
                value >>= count
            elif kind_reg == 7:
                value = (struct.unpack("<i", struct.pack("<I", value))[0] >> count) & 0xFFFFFFFF
            else:
                raise Unsupported(f"shift /{kind_reg} at {pc:#x}")
            store(operand, 4, value)
        elif op in (0x69, 0x6B):
            reg, operand, pc = modrm(pc + 1)
            if op == 0x69:
                value = u32(pc)
                pc += 4
            else:
                value = u8(pc)
                pc += 1
                if value > 127:
                    value -= 256
            regs[reg] = (load(operand, 4) * value) & 0xFFFFFFFF
        else:
            break
    return bytes(table), pc, stores
