"""Read-only dependency inventories for bounded, in-memory executable images."""
import struct

MAX_IMPORTS = 256
MACH64 = b"\xcf\xfa\xed\xfe"
FAT32 = b"\xca\xfe\xba\xbe"
FAT64 = b"\xca\xfe\xba\xbf"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def string(data, offset, limit):
    require(0 <= offset < limit <= len(data), "name range")
    end = data.find(b"\0", offset, min(offset + 1025, limit))
    require(end > offset, "empty or unterminated name")
    value = data[offset:end].decode("utf-8")
    require(value.isprintable(), "control character in name")
    return value


def resolve(mappings, address, length):
    """Translate a file-backed VA/RVA. A BSS tail cannot supply import data."""
    matches = [(offset + address - base, offset + size)
               for base, offset, size in mappings
               if base <= address and address + length <= base + size]
    require(len(matches) == 1, "unmapped or ambiguous virtual address")
    return matches[0]


def pe(data, start, size, count, magic):
    width = 8 if magic == 0x20B else 4
    dirs = start + (112 if width == 8 else 96)
    count_dirs = struct.unpack_from("<I", data, dirs - 4)[0]
    require(dirs + count_dirs * 8 <= start + size, "PE directory count")
    entry = struct.unpack_from("<I", data, start + 16)[0]
    subsystem = struct.unpack_from("<H", data, start + 68)[0]
    mappings = []
    for i in range(count):
        address, raw, ptr = struct.unpack_from("<III", data, start + size + 40*i + 12)
        require(not raw or ptr + raw <= len(data), "PE section bounds")
        if raw:
            mappings.append((address, ptr, raw))
    result = {"entry_rva": entry, "subsystem": subsystem, "imports": []}
    if count_dirs <= 1:
        return result
    directory, length = struct.unpack_from("<II", data, dirs + 8)
    if not (directory or length):
        return result
    require(directory and length >= 20, "PE import directory")
    pos, _ = resolve(mappings, directory, length)
    for i in range(min(MAX_IMPORTS + 1, length // 20)):
        lookup, timestamp, chain, name, thunk = struct.unpack_from("<5I", data, pos + 20*i)
        if not (lookup or timestamp or chain or name or thunk):
            return result
        require(i < MAX_IMPORTS and name and thunk, "invalid import descriptor")
        filename = string(data, *resolve(mappings, name, 1))
        table, limit = resolve(mappings, lookup or thunk, width)
        symbols = []
        for j in range(4097):
            at = table + j * width
            require(at + width <= limit, "PE thunk table")
            ref = int.from_bytes(data[at:at + width], "little")
            if not ref:
                break
            require(j < 4096, "PE import count")
            if ref >> (width*8-1):
                symbol = f"#{ref & 65535}"
            else:
                hint, end = resolve(mappings, ref, 3)
                symbol = string(data, hint + 2, end)
            symbols.append(symbol)
        result["imports"].append({"library": filename, "symbols": symbols})
        require(sum(len(i["symbols"]) for i in result["imports"]) <= 8192, "PE symbol limit")
    raise ValueError("unterminated PE import directory")


def elf(data, offset, count, loads):
    mappings = [(v, p, fs) for _, p, v, _, fs, _, _ in loads if fs]
    result = {"loader": None, "needed": []}
    dynamic = None
    for i in range(count):
        kind, _, pos, _, _, size = struct.unpack_from("<II4Q", data, offset + i*56)
        if kind not in (2, 3):
            continue
        require(pos + size <= len(data), "ELF metadata range")
        if kind == 3:
            require(result["loader"] is None, "duplicate PT_INTERP")
            result["loader"] = string(data, pos, pos + size)
        else:
            require(dynamic is None and size % 16 == 0 and size <= 65536, "PT_DYNAMIC")
            dynamic = (pos, size)
    if dynamic is None:
        return result
    names = []
    base = length = None
    pos, size = dynamic
    for at in range(pos, pos + size, 16):
        tag, value = struct.unpack_from("<qQ", data, at)
        if tag == 0:
            break
        if tag == 1:
            names.append(value)
            require(len(names) <= MAX_IMPORTS, "ELF dependency limit")
        elif tag == 5:
            require(base is None, "duplicate string table")
            base = value
        elif tag == 10:
            require(length is None, "duplicate string table length")
            length = value
    else:
        raise ValueError("unterminated PT_DYNAMIC")
    if names:
        require(base is not None and length, "missing ELF string table")
        at, _ = resolve(mappings, base, length)
        result["needed"] = [string(data, at + n, at + length) for n in names]
    return result


def macho(data):
    require(len(data) >= 32 and data.startswith(MACH64), "expected little-endian Mach-O 64")
    _, cpu, subtype, kind, count, size, flags, _ = struct.unpack_from("<8I", data)
    limit = 32 + size
    require(limit <= len(data) and count <= min(1024, size//8), "load commands")
    result = {"format": "Mach-O 64", "machine": cpu, "subtype": subtype, "kind": kind,
              "flags": flags, "segments": [], "needed": [], "loader": None,
              "native_profile_candidate": False}
    pos = 32
    for _ in range(count):
        require(pos + 8 <= limit, "truncated load command")
        cmd, step = struct.unpack_from("<II", data, pos)
        end = pos + step
        require(step >= 8 and not step % 8 and end <= limit, "load command range")
        if cmd == 0x19:
            require(step >= 72, "segment header")
            raw, address, mem, start, length, _, prot, nsects = struct.unpack_from(
                "<16s4Q3I", data, pos + 8)
            require(start + length <= len(data) and 72 + 80*nsects <= step, "segment bounds")
            result["segments"].append({"name": raw.split(b"\0")[0].decode("ascii"),
                                       "address": address, "offset": start, "bytes": length,
                                       "memory": mem, "protection": prot})
        elif cmd in (0xC, 0x80000018, 0x8000001F, 0x20, 0x80000023, 0xE):
            fixed = 12 if cmd == 0xE else 24
            require(step >= fixed, "Mach-O library command")
            off = struct.unpack_from("<I", data, pos+8)[0]
            require(fixed <= off < step, "Mach-O name offset")
            name = string(data, pos + off, end)
            if cmd == 0xE:
                require(result["loader"] is None, "duplicate dyld path")
                result["loader"] = name
            else:
                require(len(result["needed"]) < MAX_IMPORTS, "Mach-O dependency limit")
                result["needed"].append(name)
        elif cmd == 0x80000028:
            require(step >= 24 and "entry_offset" not in result, "LC_MAIN")
            entry = struct.unpack_from("<Q", data, pos+8)[0]
            require(entry < len(data), "Mach-O entry offset")
            result["entry_offset"] = entry
        pos = end
    require(pos == limit, "Mach-O command count")
    return result


def apple(data):
    if data.startswith(MACH64):
        return macho(data)
    require(data[:4] in (FAT32, FAT64) and len(data) >= 8, "universal header")
    count = struct.unpack_from(">I", data, 4)[0]
    stride = 20 if data.startswith(FAT32) else 32
    table = 8 + count * stride
    require(0 < count <= 32 and table <= len(data), "universal slice count")
    regions = []
    result = {"format": "Mach-O Universal", "slices": [], "native_profile_candidate": False}
    for i in range(count):
        fmt = ">5I" if stride == 20 else ">IIQQI"
        cpu, sub, at, n, align = struct.unpack_from(fmt, data, 8 + i*stride)
        require(align <= 31 and not at % (1 << align), "slice alignment")
        require(table <= at and n >= 32 and at + n <= len(data), "slice range")
        require(all(at+n <= left or at >= right for left, right in regions), "overlapping slices")
        regions.append((at, at+n))
        part = macho(data[at:at+n])
        require((cpu, sub) == (part["machine"], part["subtype"]), "slice CPU disagrees")
        result["slices"].append({"offset": at, "size": n, "image": part})
    return result
