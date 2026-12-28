"""Bounded foreign-package readers. Containers never confer trust or permissions."""
import bz2
import io
import lzma
import plistlib
import re
import stat
import struct
import zipfile
import zlib
from xml.etree import ElementTree
from xml.parsers.expat import ExpatError

LIMIT = 16 * 1024 * 1024
MEMBERS = 512
META = 256 * 1024


def check(ok, error):
    if not ok:
        raise ValueError(error)


def clean(name):
    if name.startswith("./"):
        name = name[2:]
    check(0 < len(name) <= 240 and name.isprintable() and "\\" not in name
          and ":" not in name and not name.startswith("/"), "unsupported member path")
    parts = name.split("/")
    check(len(parts) <= 24 and all(s not in ("", ".", "..") and len(s.encode()) <= 255
                                   for s in parts), "invalid path component")
    return name


def chunks(data, limit=LIMIT):
    if data.startswith(b"\x1f\x8b"):
        z = zlib.decompressobj(31)
        try:
            plain = z.decompress(data, limit+1)
        except zlib.error as exc:
            raise ValueError("invalid gzip stream") from exc
    elif data.startswith(b"\xfd7zXZ\0") or data.startswith(b"BZh"):
        z = lzma.LZMADecompressor(memlimit=64 << 20) if data[0] == 253 else bz2.BZ2Decompressor()
        try:
            plain = z.decompress(data, max_length=limit+1)
        except (lzma.LZMAError, OSError) as exc:
            raise ValueError("invalid xz/bzip2 stream") from exc
    elif data.startswith(b"\x28\xb5\x2f\xfd"):
        try:
            import zstandard
        except ImportError as exc:
            raise ValueError("zstd support requires python-zstandard") from exc
        try:
            frame = zstandard.get_frame_parameters(data)
            check(frame.window_size <= 64 << 20, "zstd window exceeds limit")
            check(frame.content_size == zstandard.CONTENTSIZE_UNKNOWN or
                  frame.content_size <= limit, "zstd content exceeds limit")
            raw = zstandard.ZstdDecompressor().decompress(
                data, max_output_size=limit+1, allow_extra_data=False)
            check(len(raw) <= limit, "oversize zstd stream")
            # Some python-zstandard versions ignore allow_extra_data on
            # unknown-size frames. Only replay after bounding the first frame.
            if frame.content_size in (0, zstandard.CONTENTSIZE_UNKNOWN):
                reader = zstandard.ZstdDecompressor().decompressobj()
                check(reader.decompress(data) == raw and reader.eof and not reader.unused_data,
                      "incomplete frame or trailing data")
            return raw
        except zstandard.ZstdError as exc:
            raise ValueError("invalid zstd stream") from exc
    else:
        check(len(data) <= limit, "member too large")
        return data
    check(z.eof and not z.unused_data and len(plain) <= limit, "truncated, extra or oversize stream")
    return plain


class Contents:
    def __init__(self):
        self.files = {}
        self.dirs = set()
        self.explicit = set()
        self.total = 0

    def add(self, name, data):
        directory = data is None
        if directory and name in (".", "./"):
            return
        path = clean(name.removesuffix("/") if directory else name)
        check(path not in self.explicit and len(self.explicit) < MEMBERS, "duplicate or too many entries")
        self.explicit.add(path)
        parts = path.split("/")
        for i in range(1, len(parts)):
            parent = "/".join(parts[:i])
            check(parent not in self.files, "ancestor is a file")
            self.dirs.add(parent)
        if directory:
            check(path not in self.files, "file/directory collision")
            self.dirs.add(path)
        else:
            check(path not in self.dirs, "directory/file collision")
            self.total += len(data)
            check(self.total <= LIMIT, "expanded data limit")
            self.files[path] = data


def tar(raw):
    contents = Contents()
    p = 0
    for _ in range(MEMBERS+1):
        header = raw[p:p+512]
        check(len(header) == 512, "short tar header")
        if not any(header):
            check(len(raw)-p >= 1024 and not any(raw[p:]), "tar end markers")
            return contents.files
        def number(field):
            digits = field.strip(b" \0")
            check(re.fullmatch(b"[0-7]+", digits), "invalid tar number")
            return int(digits, 8)
        check(number(header[148:156]) == sum(header[:148])+256+sum(header[156:]), "tar checksum")
        size = number(header[124:136])
        name = header[:100].split(b"\0", 1)[0].decode("utf-8")
        if header[257:263] == b"ustar\0":
            prefix = header[345:500].split(b"\0", 1)[0].decode("utf-8")
            if prefix:
                name = prefix + "/" + name
        kind = header[156]
        p += 512
        check(p + size <= len(raw), "short tar body")
        if kind == ord("5"):
            check(not size, "directory contains data")
            contents.add(name, None)
        elif kind in (0, ord("0")):
            contents.add(name, raw[p:p+size])
        else:
            raise ValueError("tar links, special files and extension records unsupported")
        p += (size + 511) & ~511
    raise ValueError("too many tar entries")


def deb_fields(text):
    check(0 < len(text) <= META, "Debian control size")
    fields = {}
    key = None
    for line in text.decode("utf-8").splitlines():
        if line.startswith((" ", "\t")):
            check(key, "unexpected continuation")
            fields[key] += "\n"+line[1:]
        elif line:
            key, sep, value = line.partition(":")
            key = key.lower()
            check(sep and re.fullmatch(r"[a-z0-9-]+", key) and key not in fields, "control field")
            fields[key] = value.strip()
        else:
            key = None
    check(all(fields.get(s) for s in ("package", "version", "architecture")), "missing control fields")
    return {k: fields[k] for k in ("package", "version", "architecture", "depends", "pre-depends",
                                  "provides", "conflicts", "replaces") if k in fields}


def deb(items):
    names = list(items)
    check(len(names) >= 3 and names[0] == "debian-binary" and items[names[0]] == b"2.0\n",
          "Debian archive")
    for name, kind in zip(names[1:3], ("control", "data")):
        check(re.fullmatch(kind+r"\.tar(?:\.(?:gz|xz|zst|bz2))?", name), "Debian member type")
    meta = tar(chunks(items[names[1]], 2 << 20))
    fields = deb_fields(meta.get("control", b""))
    scripts = sorted(set(meta) & {"preinst", "postinst", "prerm", "postrm", "config", "triggers"})
    return {"format": "DEB", "members": names, "control": fields, "maintainer_files": scripts}, tar(chunks(items[names[2]]))


def pacman(data):
    files = tar(chunks(data))
    if ".PKGINFO" not in files:
        return {"format": "TAR"}, files
    raw = files[".PKGINFO"]
    check(len(raw) <= META, "Arch metadata size")
    fields = {}
    for line in raw.decode("utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        key, sep, value = line.partition(" = ")
        check(sep and key and value, "Arch metadata field")
        if key in ("pkgname", "pkgver", "arch", "depend", "optdepend", "provides", "conflict", "replaces"):
            fields.setdefault(key, []).append(value)
    check(all(len(fields.get(key, [])) == 1 for key in ("pkgname", "pkgver", "arch")), "Arch identity")
    return {"format": "pkg.tar", "control": fields, "install_script": ".INSTALL" in files}, files


def manifest(data):
    check(len(data) <= META and b"\0" not in data and b"<!DOCTYPE" not in data.upper(), "unsafe XML")
    try:
        root = ElementTree.fromstring(data.decode("utf-8-sig"))
    except ElementTree.ParseError as exc:
        raise ValueError("manifest XML") from exc
    check(root.tag.split("}")[-1] == "Package", "expected Package root")
    identities = root.findall("{*}Identity")
    check(len(identities) == 1, "package identity")
    identity = identities[0].attrib
    check(all(identity.get(key) for key in ("Name", "Publisher", "Version")), "incomplete identity")
    return {"format": "AppX/MSIX", "declared_identity": identity,
            "applications": [x.attrib for x in root.findall("{*}Applications/{*}Application")],
            "dependencies": [x.attrib for x in root.findall("{*}Dependencies/*")],
            "capabilities": [x.get("Name") for x in root.findall("{*}Capabilities/*")]}


def plist(data):
    check(0 < len(data) <= META, "plist size")
    if not data.startswith(b"bplist00"):
        check(b"\0" not in data and b"<!ENTITY" not in data.upper(), "unsupported plist encoding")
    try:
        obj = plistlib.loads(data)
    except (ValueError, TypeError, RecursionError, OverflowError, plistlib.InvalidFileException,
            struct.error, IndexError, ExpatError) as exc:
        raise ValueError("invalid plist") from exc
    check(isinstance(obj, dict), "plist is not a dictionary")
    return obj


def apple_app(path, files):
    obj = plist(files[path])
    exe = obj.get("CFBundleExecutable")
    check(isinstance(exe, str) and "/" not in exe and clean(exe) == exe, "bundle executable")
    name = path.removesuffix("Info.plist") + "MacOS/" + exe
    check(name in files, "bundle executable missing")
    result = {"executable": name}
    for key in ("CFBundleName", "CFBundleIdentifier", "CFBundleShortVersionString", "CFBundleVersion"):
        if key in obj:
            check(isinstance(obj[key], str), "bundle metadata")
            result[key] = obj[key]
    return result


def zip_package(data):
    contents = Contents()
    # Limit the record count before ZipFile constructs an object for every member.
    end = data.rfind(b"PK\x05\x06", max(0, len(data)-65557))
    check(end >= 0 and end+22 <= len(data), "ZIP trailer")
    disk, start, here, total, length, offset, comment = struct.unpack_from("<4H2IH", data, end+4)
    check(not disk and not start and here == total <= MEMBERS and offset + length == end
          and end + 22 + comment == len(data), "split, ZIP64 or oversized ZIP")
    pos = offset
    for _ in range(total):
        check(pos+46 <= end and data[pos:pos+4] == b"PK\x01\x02", "ZIP directory")
        pos += 46 + sum(struct.unpack_from("<3H", data, pos+28))
    check(pos == end, "ZIP directory count")
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        for info in archive.infolist():
            check(info.filename == info.orig_filename and not info.flag_bits & 1, "encrypted or truncated name")
            kind = stat.S_IFMT(info.external_attr >> 16) if info.create_system == 3 else 0
            check(kind in (0, stat.S_IFDIR if info.is_dir() else stat.S_IFREG), "ZIP special file")
            check(info.compress_type in (0, 8) and info.file_size <= LIMIT-contents.total, "ZIP size or method")
            check(not info.is_dir() or info.file_size == 0, "data in directory entry")
            with archive.open(info) as src:
                value = src.read(info.file_size+1)
            check(len(value) == info.file_size, "ZIP content length")
            contents.add(info.filename, None if info.is_dir() else value)
    files = contents.files
    check(files, "empty archive")
    if "AppxManifest.xml" in files:
        return manifest(files["AppxManifest.xml"]), files
    bundles = [apple_app(s, files) for s in files if s.endswith(".app/Contents/Info.plist")]
    if bundles:
        return {"format": "macOS app ZIP", "applications": bundles}, files
    return {"format": "ZIP"}, files


def dmg(data):
    header = data[-512:]
    check(len(header) == 512 and header[:4] == b"koly" and
          struct.unpack_from(">I", header, 8)[0] == 512, "UDIF header")
    off, size = struct.unpack_from(">QQ", header, 216)
    check(0 < size <= META and off + size <= len(data)-512, "UDIF metadata range")
    raw = data[off:off+size]
    info = plist(raw)
    resource = info.get("resource-fork", {})
    check(isinstance(resource, dict), "UDIF resource fork")
    maps = resource.get("blkx", [])
    check(isinstance(maps, list) and len(maps) <= MEMBERS, "UDIF blocks")
    return {"format": "UDIF", "block_maps": len(maps)}, {"resources.plist": raw}


def inventory(properties, files):
    return {**properties, "native_profile_candidate": False, "signature_checked": False,
            "files": [{"path": name, "bytes": len(raw)} for name, raw in files.items()],
            "unpacked_bytes": sum(map(len, files.values()))}
