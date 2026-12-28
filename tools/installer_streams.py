"""Read-only, bounded directory and table reader for Windows Installer packages.

MS-CFB layout: https://learn.microsoft.com/openspecs/windows_protocols/ms-cfb/
Only root-level streams are supported. No COM calls, script engine or custom
actions are involved. A class ID by itself is insufficient to identify an MSI.
"""
import codecs
import struct

MAGIC = bytes.fromhex("d0cf11e0a1b11ae1")
INSTALLER = bytes.fromhex("84100c0000000000c000000000000046")
FREE, END, FAT, DIF = 0xffffffff, 0xfffffffe, 0xfffffffd, 0xfffffffc
B64 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._"
LIMIT = 16 << 20


def require(ok, message):
    if not ok:
        raise ValueError(message)


def uint(buf, offset, width=4):
    require(0 <= offset <= len(buf)-width, "short compound field")
    return int.from_bytes(buf[offset:offset+width], "little")


def stream_name(name):
    prefix = "tables/" if name.startswith("\u4840") else "streams/"
    if prefix == "tables/":
        name = name[1:]
    result = []
    for c in name:
        v = ord(c)
        if 0x3800 <= v < 0x4800:
            k = v-0x3800
            result.extend((B64[k & 63], B64[k >> 6]))
        elif 0x4800 <= v < 0x4840:
            result.append(B64[v-0x4800])
        else:
            result.append(c if c.isprintable() else f"U+{v:04X}")
    name = "".join(result)
    require(name and name not in (".", "..") and "/" not in name and "\\" not in name, "stream path")
    return prefix + name


def streams(data):
    require(len(data) <= LIMIT and len(data) >= 512 and data[:8] == MAGIC, "CFB signature or size")
    version, endian, shift, mini = struct.unpack_from("<4H", data, 26)
    require((version, shift) in ((3, 9), (4, 12)) and endian == 65534 and mini == 6, "CFB geometry")
    sector = 1 << shift
    count = len(data)//sector - 1
    require(count >= 2 and not len(data) % sector, "partial CFB sector")
    nd, nf, first, _, cutoff, ms, nm, ds, nx = struct.unpack_from("<9I", data, 40)
    require(cutoff == 4096 and 0 < nf <= count and nm <= count and nx <= count, "CFB allocation counts")
    require((not nd if version == 3 else 0 < nd <= count), "directory length")
    used = set()

    def block(i):
        require(0 <= i < count, "CFB sector outside file")
        return data[(i+1)*sector:(i+2)*sector]

    def words(buf):
        return struct.unpack(f"<{len(buf)//4}I", buf)

    fat_ids = [i for i in words(data[76:512]) if i != FREE]
    extra = set()
    for _ in range(nx):
        require(ds not in extra, "duplicate DIFAT")
        extra.add(ds)
        entries = words(block(ds))
        fat_ids.extend(i for i in entries[:-1] if i != FREE)
        ds = entries[-1]
    require(ds in (END, FREE) and len(fat_ids) == nf and len(set(fat_ids)) == nf
            and not extra.intersection(fat_ids), "CFB FAT list")
    used.update(extra)
    used.update(fat_ids)
    table = words(b"".join(block(i) for i in fat_ids))
    require(len(table) >= count and all(table[i] == FAT for i in fat_ids)
            and all(table[i] == DIF for i in extra), "CFB FAT markers")

    def read(index, size, mapping, claimed, width, fetch):
        if size == 0:
            require(index in (0, END, FREE), "nonempty sector chain")
            return b""
        require(size is None or size <= LIMIT, "oversize stream")
        out = bytearray()
        while index != END:
            require(index < len(mapping) and index not in claimed, "cycle or shared compound sector")
            require(size is None or len(out) < size, "long compound chain")
            claimed.add(index)
            out.extend(fetch(index))
            index = mapping[index]
        require(size is None or len(out) >= size, "short compound chain")
        require(not len(out) % width, "partial stream sector")
        return bytes(out[:size])

    def regular(index, size):
        return read(index, size, table, used, sector, block)

    directory = regular(first, nd*sector if version == 4 else None)
    require(128 <= len(directory) <= 1024*1024 and directory[66] == 5, "invalid CFB root")
    mini_table = words(regular(ms, nm*sector))
    backing = regular(uint(directory, 116), uint(directory, 120, 8))
    def small(i):
        require((i+1)*64 <= len(backing), "mini sector outside stream")
        return backing[i*64:(i+1)*64]

    claimed = set()
    visit = [uint(directory, 76)]
    seen = {0}
    entries = {}
    while visit:
        i = visit.pop()
        if i == FREE:
            continue
        require(i < len(directory)//128 and i not in seen and len(seen) <= 512,
                "invalid compound directory tree")
        seen.add(i)
        entry = directory[128*i:128*(i+1)]
        length = uint(entry, 64, 2)
        require(2 < length <= 64 and not length % 2 and entry[length-2:length] == b"\0\0",
                "CFB stream name")
        require(entry[66] == 2 and uint(entry, 76) == FREE, "nested storages unsupported")
        visit.extend(struct.unpack_from("<II", entry, 68))
        label = stream_name(entry[:length-2].decode("utf-16-le"))
        require(label not in entries, "duplicate stream")
        start, size = struct.unpack_from("<IQ", entry, 116)
        entries[label] = (regular(start, size) if size >= cutoff else
                          read(start, size, mini_table, claimed, 64, small))
    return directory[80:96], entries


def pool(files):
    header = files["tables/_StringPool"]
    raw = files["tables/_StringData"]
    require(4 <= len(header) <= 4*262145 and len(header) % 4 == 0, "MSI pool length")
    options = uint(header, 0)
    page = options & 0x7fffffff
    codec = {0: "cp1252", 65001: "utf-8", 20127: "ascii", 1200: "utf-16-le"}.get(page, f"cp{page}")
    try:
        codecs.lookup(codec)
    except LookupError as exc:
        raise ValueError("unsupported MSI code page") from exc
    entries = [None]
    offset, i = 0, 4
    while i < len(header):
        length, refs = struct.unpack_from("<HH", header, i)
        i += 4
        if not length and refs:
            length = uint(header, i)
            i += 4
        require(offset+length <= len(raw), "short MSI string data")
        entries.append(raw[offset:offset+length].decode(codec) if length else "")
        offset += length
    require(offset == len(raw), "extra MSI string data")
    return entries, 3 if options >> 31 else 2, page


def properties(files):
    strings, width, page = pool(files)
    result = {"format": "MSI", "code_page": page, "properties": {}, "cabinets": [],
              "custom_actions_present": bool(files.get("tables/CustomAction"))}

    def ref(data, offset):
        index = uint(data, offset, width)
        require(index < len(strings), "MSI string reference")
        return strings[index]

    # Each table is column-major. Resolve offsets from _Columns because the
    # integer width of sequence fields varies between installer databases.
    columns = files.get("tables/_Columns", b"")
    rows, rest = divmod(len(columns), 2*width + 4)
    require(not rest and rows <= 16384, "MSI column metadata")
    schemas = {"Property": {}, "Media": {}, "File": {}}
    for i in range(rows):
        table = ref(columns, i*width)
        if table not in schemas:
            continue
        index = uint(columns, rows*width + i*2, 2) ^ 0x8000
        column = ref(columns, (width+2)*rows + i*width)
        descriptor = uint(columns, (2*width+2)*rows + i*2, 2) ^ 0x8000
        is_text = bool(descriptor & 0x800)
        size = width if is_text else descriptor & 0xff
        require(1 <= index <= 64 and index not in schemas[table] and column
                and len(column) <= 128 and size in (2, 3, 4), "invalid MSI column")
        schemas[table][index] = (column, size, is_text)

    def records(name, fields, limit):
        buf = files.get("tables/" + name, b"")
        if not buf:
            return 0, []
        schema = schemas[name]
        require(schema and max(schema) == len(schema), "incomplete MSI schema")
        stride = sum(c[1] for c in schema.values())
        count, rest = divmod(len(buf), stride)
        require(not rest and count <= 65536, "MSI row count")
        selected = [{} for _ in range(min(count, limit))]
        off = 0
        for index in sorted(schema):
            label, size, text = schema[index]
            if label in fields:
                require(text == fields[label], "unexpected MSI field type")
                for i, record in enumerate(selected):
                    require(label not in record, "duplicate MSI column")
                    at = off + i*size
                    if text:
                        record[label] = ref(buf, at)
                    else:
                        value = uint(buf, at, size)
                        record[label] = value - (1 << (size*8-1)) if value else None
            off += count*size
        require(not selected or selected[0].keys() == fields.keys(), "missing MSI column")
        return count, selected

    allowed = {"Manufacturer", "ProductCode", "ProductVersion", "ProductName",
               "ProductLanguage", "UpgradeCode", "ALLUSERS"}
    count, pairs = records("Property", {"Property": True, "Value": True}, 8192)
    require(count <= 8192, "MSI properties limit")
    for record in pairs:
        key, value = record["Property"], record["Value"]
        if key in allowed:
            require(key not in result["properties"], "duplicate MSI property")
            require(value is None or len(value) <= 4096, "oversize property")
            result["properties"][key] = value

    count, media = records("Media", {"Cabinet": True}, 512)
    require(count <= 512, "MSI media rows")
    for row in media:
        cabinet = row["Cabinet"]
        if cabinet:
            require(len(cabinet) <= 1024, "oversize cabinet name")
            embedded = cabinet.startswith("#")
            result["cabinets"].append({"name": cabinet[1:] if embedded else cabinet,
                "embedded": embedded, "in_package": embedded and "streams/"+cabinet[1:] in files})

    rows, members = records("File", {"File": True, "FileName": True, "FileSize": False}, 512)
    result["declared_file_count"] = rows
    result["declared_files"] = []
    for row in members:
        name, size = row["FileName"], row["FileSize"]
        require(name is not None and len(name) <= 1024 and (size is None or size >= 0),
                "invalid MSI file record")
        identifier = row["File"]
        require(identifier and len(identifier) <= 255, "MSI file identifier")
        result["declared_files"].append({"id": identifier, "name": name, "bytes": size})
    return result


def inspect(data):
    clsid, files = streams(data)
    if clsid == INSTALLER and {"tables/_StringPool", "tables/_StringData", "tables/_Tables"} <= files.keys():
        return properties(files), files
    return {"format": "CFB", "root_clsid_le": clsid.hex()}, files


def payload(info, streams, supplied, decoder):
    """Match uncompressed cabinet entries to File IDs, independent of paths."""
    require(info["format"] == "MSI" and info["cabinets"], "no MSI cabinet records")
    require(info["declared_file_count"] == len(info["declared_files"]) <= 512,
            "MSI payload exceeds file limit")
    expected = {entry["id"]: entry["bytes"] for entry in info["declared_files"]}
    require(len(expected) == info["declared_file_count"], "duplicate File identifier")
    used = set()
    members = {}
    total = 0
    for cabinet in info["cabinets"]:
        name = cabinet["name"]
        if cabinet["embedded"]:
            data = streams.get("streams/"+name)
        else:
            # Untrusted Media records are never interpreted as filenames on disk.
            data = supplied.get(name)
            used.add(name)
        require(data is not None, f"missing cabinet {name!r}")
        _, content = decoder(data)
        for key, raw in content.items():
            total += len(raw)
            require(total <= LIMIT, "combined cabinet payload limit")
            require(key not in members and key in expected and expected[key] == len(raw),
                    "cabinet record does not match MSI File table")
            members[key] = raw
    require(used == supplied.keys() and members.keys() == expected.keys(),
            "extra cabinet or missing payload files")
    return info, members
