"""One Microsoft Cabinet, stored or MSZIP, no linked cabinets or execution."""
import struct
import zlib

LIMIT = 16 << 20


def require(ok, message):
    if not ok:
        raise ValueError(message)


def checksum(buf):
    size = len(buf) & ~3
    x = int.from_bytes(buf[size:], "big")
    for value, in struct.iter_unpack("<I", buf[:size]):
        x ^= value
    return x


def unpack(data):
    require(36 <= len(data) <= LIMIT and data.startswith(b"MSCF"), "CAB signature or size")
    _, size, _, offset, _, minor, major, folders, files, flags, _, index = struct.unpack_from(
        "<5I2B5H", data, 4)
    require(size == len(data) and (major, minor) == (1, 3) and not flags & ~4 and not index,
            "unsupported or split cabinet")
    require(0 < folders <= 128 and 0 < files <= 512 and 36 <= offset < size, "CAB directory")
    folder_extra = block_extra = 0
    pos = 36
    if flags & 4:
        require(size >= 40, "CAB reserve header")
        extra, folder_extra, block_extra = struct.unpack_from("<HBB", data, 36)
        pos = 40 + extra
    require(pos + (8+folder_extra)*folders <= offset, "CAB folder records")
    directory = []
    for i in range(folders):
        start, blocks, method = struct.unpack_from("<IHH", data, pos + i*(8+folder_extra))
        require(method in (0, 1) and 0 < blocks <= 1024, "unsupported cabinet compression")
        directory.append((start, blocks, method))
    entries = {}
    total = 0
    pos = offset
    for _ in range(files):
        require(pos + 16 <= size, "short CFFILE")
        length, start, folder, _, _, attr = struct.unpack_from("<II4H", data, pos)
        pos += 16
        end = data.find(b"\0", pos, pos+1025)
        require(end > pos and folder < folders, "missing filename or split member")
        name = data[pos:end].decode("utf-8" if attr & 0x80 else "cp1252").replace("\\", "/")
        require(name.isprintable() and ":" not in name and name not in entries and
                all(x not in ("", ".", "..") for x in name.split("/")), "unsafe cabinet member")
        total += length
        require(total <= LIMIT, "CAB payload limit")
        entries[name] = (folder, start, length)
        pos = end+1
    expanded = 0
    buffers = []
    for start, blocks, method in directory:
        require(pos <= start < size, "overlapping cabinet folder")
        pos = start
        buf = bytearray()
        for _ in range(blocks):
            require(pos + 8 + block_extra <= size, "CFDATA header")
            crc, packed, plain = struct.unpack_from("<IHH", data, pos)
            at = pos + 8 + block_extra
            end = at + packed
            require(0 < plain <= 32768 and end <= size and 0 < packed <= 38912, "CFDATA length")
            require(not crc or checksum(data[pos+4:end]) == crc, "CFDATA checksum")
            expanded += plain
            require(expanded <= LIMIT, "CAB expansion limit")
            raw = data[at:end]
            if method == 1:
                require(raw.startswith(b"CK"), "MSZIP marker")
                options = {"zdict": bytes(buf[-32768:])} if buf else {}
                inflater = zlib.decompressobj(-15, **options)
                try:
                    raw = inflater.decompress(raw[2:], plain+1)
                except zlib.error as exc:
                    raise ValueError("invalid MSZIP stream") from exc
                require(inflater.eof and not inflater.unused_data, "incomplete MSZIP block")
            require(len(raw) == plain, "CFDATA decoded length")
            buf.extend(raw)
            pos = end
        buffers.append(bytes(buf))
    result = {}
    for name, (folder, start, length) in entries.items():
        require(start + length <= len(buffers[folder]), "cabinet member range")
        result[name] = buffers[folder][start:start+length]
    return {"format": "CAB", "folders": folders}, result
