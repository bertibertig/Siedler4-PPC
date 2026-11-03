"""The Lua tables CGameScriptManager registers (S4_Main.exe 0x004875F0
for the constants, 0x00487750 for the functions), read from the user's
exe for make_exedata.py. Both functions are a flat list of
push/push/.../call; the calls' arguments name the table and the exe's
data behind it:

    0x0047F580 (table, prefix, {u32 id, char *name}[], count): one
               constant per entry, the name without the prefix (only names
               longer than it)
    0x0047F4D0 (table, key, double): one constant
    0x0047F540 (table, {char *name, u32 pad, double value}[] up to name 0)
    0x0047F490 (table, {char *name, function}[] up to name or function 0)

CAIScripting (vtable 0x005F6F78, RTTI .?AVCAIScripting@@) registers the
table AI in its own method 0x0050FEC0 with the Lua API directly: the
table name pushed at 0x0050FEE9, then three lists loaded with mov esi:
{char *name, int value}[] (0x0050FEFD), {char *name, function}[]
(0x0050FF34, 0x0050FF6D), each up to name 0.

constants() returns the records table NUL key NUL double (little-endian),
functions() table NUL name NUL u32 address: the port registers its
reconstructed functions under these names and a logging stand-in for the
rest.
"""

import struct

CONSTANTS = (0x004875F0, 0x00487750)
FUNCTIONS = (0x00487750, 0x00487845)

ENUM, CONST, LIST, FUNCS = 0x0047F580, 0x0047F4D0, 0x0047F540, 0x0047F490

AI_TABLE, AI_CONSTANTS, AI_FUNCTIONS = 0x0050FEE9, 0x0050FEFD, (0x0050FF34, 0x0050FF6D)


def _calls(image, base, start, stop):
    """(target, [args in call order]) for every call between start and stop."""
    at, pushes = start - base, []
    while at < stop - base:
        op = image[at]
        if op == 0x68:
            pushes.append(struct.unpack_from("<I", image, at + 1)[0])
            at += 5
        elif op == 0x6A:
            pushes.append(image[at + 1])
            at += 2
        elif op == 0xE8:
            target = base + at + 5 + struct.unpack_from("<i", image, at + 1)[0]
            yield target, pushes[::-1]
            pushes = []
            at += 5
        elif op == 0x8B and image[at + 1] == 0xCE:     # mov ecx, esi
            at += 2
        elif image[at:at + 4] == b"\x8B\x74\x24\x08":  # mov esi, [esp+8]
            at += 4
        elif op in (0x56, 0x5E):       # push / pop esi
            at += 1
        elif op == 0xC3:
            return
        else:
            raise ValueError(f"lua_tables: opcode 0x{op:02X} at 0x{base + at:08X}")


def _string(image, base, address):
    end = image.index(b"\0", address - base)
    return image[address - base:end]


def _ai(image, base):
    """CAIScripting's table name and list addresses (see above)."""
    def operand(at, opcode):
        if image[at - base] != opcode:
            raise ValueError(f"lua_tables: no opcode 0x{opcode:02X} at 0x{at:08X} (CAIScripting)")
        return struct.unpack_from("<I", image, at - base + 1)[0]

    return (operand(AI_TABLE, 0x68), operand(AI_CONSTANTS, 0xBE),
            [operand(at, 0xBE) for at in AI_FUNCTIONS])


def constants(pe):
    base = pe.OPTIONAL_HEADER.ImageBase
    image = pe.get_memory_mapped_image()
    out = bytearray()

    def add(table, key, value):
        nonlocal out
        out += _string(image, base, table) + b"\0" + key + b"\0" + struct.pack("<d", value)

    for target, args in _calls(image, base, *CONSTANTS):
        if target == ENUM:
            table, prefix, entries, count = args
            skip = len(_string(image, base, prefix))
            for i in range(count):
                value, name = struct.unpack_from("<iI", image, entries - base + i * 8)
                name = _string(image, base, name)
                if len(name) > skip:
                    add(table, name[skip:], float(value))
        elif target == CONST:
            table, key, low, high = args
            value = struct.unpack("<d", struct.pack("<II", low, high))[0]
            add(table, _string(image, base, key), value)
        elif target == LIST:
            table, entries = args
            at = entries - base
            while True:
                name, _, value = struct.unpack_from("<IId", image, at)
                if name == 0:
                    break
                add(table, _string(image, base, name), value)
                at += 16
        else:
            raise ValueError(f"lua_tables: call 0x{target:08X} in the constants")
    table, entries, _ = _ai(image, base)
    at = entries - base
    while True:
        name, value = struct.unpack_from("<Ii", image, at)
        if name == 0:
            break
        add(table, _string(image, base, name), float(value))
        at += 8
    return bytes(out)


def functions(pe):
    base = pe.OPTIONAL_HEADER.ImageBase
    image = pe.get_memory_mapped_image()
    out = bytearray()

    for target, args in _calls(image, base, *FUNCTIONS):
        if target != FUNCS:
            raise ValueError(f"lua_tables: call 0x{target:08X} in the functions")
        table, entries = args
        at = entries - base
        while True:
            name, function = struct.unpack_from("<II", image, at)
            if name == 0 or function == 0:
                break
            out += _string(image, base, table) + b"\0" + _string(image, base, name) + b"\0"
            out += struct.pack("<I", function)
            at += 8
    table, _, lists = _ai(image, base)
    for entries in lists:
        at = entries - base
        while True:
            name, function = struct.unpack_from("<II", image, at)
            if name == 0:
                break
            out += _string(image, base, table) + b"\0" + _string(image, base, name) + b"\0"
            out += struct.pack("<I", function)
            at += 8
    return bytes(out)
