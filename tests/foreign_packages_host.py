"""Pure in-memory input fixtures. Nothing under test executes a package."""
import bz2
import gzip
import io
import lzma
from pathlib import Path
import plistlib
import re
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import unittest
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import compat_inspect as compat
import foreign_images as images
import foreign_packages as packages


def tar(items):
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w", format=tarfile.USTAR_FORMAT) as t:
        for name, body in items:
            info = tarfile.TarInfo(name)
            if body is None:
                info.type = tarfile.SYMTYPE
                info.linkname = "/outside"
                t.addfile(info)
            else:
                info.size = len(body)
                t.addfile(info, io.BytesIO(body))
    return buf.getvalue()


def zip_data(items):
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        for path, body in items:
            z.writestr(path, body)
    return buf.getvalue()


def ar(name, body):
    head = f"{name:<16}{0:<12}{0:<6}{0:<6}{100644:<8}{len(body):<10}\x60\n".encode()
    return head + body + (b"\n" if len(body) % 2 else b"")


def deb():
    metadata = b"Package: test\nVersion: 1.0-2\nArchitecture: amd64\nDepends: libc6,\n zlib1g\n"
    control = tar([("./control", metadata), ("postinst", b"do not run")])
    body = tar([("./usr/share/test.txt", b"data")])
    return (b"!<arch>\n" + ar("debian-binary", b"2.0\n") +
            ar("control.tar.gz", gzip.compress(control)) + ar("data.tar.xz", lzma.compress(body)))


def cfb(data):
    """Minimal version 3 compound document with a single mini stream."""
    assert len(data) <= 64
    free, end = 0xffffffff, 0xfffffffe
    header = bytearray(512)
    header[:8] = compat.installer_streams.MAGIC
    struct.pack_into("<5H", header, 24, 62, 3, 65534, 9, 6)
    struct.pack_into("<9I", header, 40, 0, 1, 1, 0, 4096, 2, 1, end, 0)
    struct.pack_into("<109I", header, 76, 0, *([free]*108))
    fat = struct.pack("<128I", 0xfffffffd, end, end, end, *([free]*124))
    directory = bytearray(512)
    for pos, name, kind, child, start, size in (
            (0, "Root Entry", 5, 1, 3, 64), (128, "Info", 2, free, 0, len(data))):
        text = (name+"\0").encode("utf-16-le")
        directory[pos:pos+len(text)] = text
        struct.pack_into("<HBB3I", directory, pos+64, len(text), kind, 1, free, free, child)
        struct.pack_into("<IQ", directory, pos+116, start, size)
    mini_fat = struct.pack("<128I", end, *([free]*127))
    return bytes(header)+fat+bytes(directory)+mini_fat+data.ljust(512, b"\0")


def microsoft_cab(body, compression):
    import zlib
    encoded = body
    if compression:
        compressor = zlib.compressobj(wbits=-15)
        encoded = b"CK"+compressor.compress(body)+compressor.flush()
    record = struct.pack("<II4H", len(body), 0, 0, 0, 0, 0) + b"item\0"
    block = struct.pack("<HH", len(encoded), len(body)) + encoded
    block = struct.pack("<I", compat.cabinet.checksum(block)) + block
    start = 44+len(record)
    header = struct.pack("<4s5I2B5H", b"MSCF", 0, start+len(block), 0, 44, 0, 3, 1, 1, 1, 0, 0, 0)
    return header + struct.pack("<IHH", start, 1, compression) + record + block


class Installer(unittest.TestCase):
    def test_compound(self):
        blob = cfb(b"hello")
        metadata, files = compat.unpack(blob)
        self.assertEqual(metadata["format"], "CFB")
        self.assertEqual(files["streams/Info"], b"hello")
        self.assertRaises(ValueError, compat.unpack, blob[:-1])
        for offset, target in ((516, 1), (1024+128+72, 1), (1536, 0), (1024+116, 1)):
            damaged = bytearray(blob)
            struct.pack_into("<I", damaged, offset, target)
            self.assertRaises(ValueError, compat.unpack, bytes(damaged))

    def test_installer_cabinets(self):
        payload = compat.installer_streams.payload
        decode = compat.cabinet.unpack
        body = b"Windows cabinet"
        for method in (0, 1):
            cab = microsoft_cab(body, method)
            self.assertEqual(compat.unpack(cab)[1], {"item": body})
            self.assertRaises(ValueError, decode, cab[:-1]+bytes([cab[-1]^1]))
            info = {"format": "MSI", "cabinets": [{"embedded": False, "name": "a.cab"}],
                    "declared_file_count": 1, "declared_files": [{"id": "item", "bytes": len(body)}]}
            self.assertRaises(ValueError, payload, info, {}, {}, decode)
            self.assertEqual(payload(info, {}, {"a.cab": cab}, decode)[1]["item"], body)
            info["cabinets"][0]["embedded"] = True
            self.assertEqual(payload(info, {"streams/a.cab": cab}, {}, decode)[1]["item"], body)
            info["declared_files"][0]["bytes"] += 1
            self.assertRaises(ValueError, payload, info, {"streams/a.cab": cab}, {}, decode)

    def test_msi_table_names(self):
        decode = compat.installer_streams.stream_name
        self.assertEqual(decode("䡀㼿䕷䑬㹪䒲䠯"), "tables/_StringPool")
        self.assertEqual(decode("䡀䌏䈯"), "tables/File")
        self.assertEqual(decode("䡀䕙䓲䕨䜷"), "tables/Property")


class Packages(unittest.TestCase):
    def test_debian(self):
        data = deb()
        obj = compat.inspect(data)
        self.assertEqual(obj["format"], "DEB")
        self.assertEqual(obj["control"]["depends"], "libc6,\nzlib1g")
        self.assertEqual(obj["maintainer_files"], ["postinst"])
        self.assertEqual(compat.unpack(data)[1], {"usr/share/test.txt": b"data"})
        self.assertRaises(ValueError, compat.unpack, data[:-8])
        self.assertRaises(ValueError, compat.unpack, data.replace(b"2.0\n", b"1.0\n", 1))

    def test_arch(self):
        meta = b"pkgname = demo\npkgver = 1.3-1\narch = any\ndepend = a\ndepend = b\n"
        raw = tar([(".PKGINFO", meta), (".INSTALL", b"ignored"), ("usr/share/doc/demo", b"ok")])
        codecs = [gzip.compress, bz2.compress, lzma.compress]
        try:
            import zstandard
        except ImportError:
            pass
        else:
            codecs.extend([zstandard.ZstdCompressor().compress,
                           zstandard.ZstdCompressor(write_content_size=False).compress])
        self.assertEqual(compat.inspect(raw)["format"], "pkg.tar")
        for codec in codecs:
            with self.subTest(codec=codec):
                compressed = codec(raw)
                obj = compat.inspect(compressed)
                self.assertEqual(obj["control"]["depend"], ["a", "b"])
                self.assertTrue(obj["install_script"])
                self.assertRaises(ValueError, packages.chunks, compressed, 512)
                self.assertRaises(ValueError, packages.chunks, compressed + b"bad")
                self.assertRaises(ValueError, packages.chunks, compressed + compressed)
                self.assertRaises(ValueError, packages.chunks, compressed[:-1])

    def test_links_and_paths(self):
        self.assertRaises(ValueError, compat.unpack, tar([("out", None)]))
        for name in ("../escape", "/abs", "C:/dest", "a//b", "a\\b", "a/../b", "a/./b"):
            self.assertRaises(ValueError, compat.unpack, tar([(name, b"data")]))
            self.assertRaises(ValueError, compat.unpack, zip_data([(name, b"data")]))
        link = zipfile.ZipInfo("shortcut")
        link.create_system = 3
        link.external_attr = (stat.S_IFLNK | 0o777) << 16
        self.assertRaises(ValueError, compat.unpack, zip_data([(link, b"../")]))
        for items in ([("a", b"1"), ("a/file", b"2")], [("a/b", b"2"), ("a", b"1")],
                      [("a", b"1"), ("./a", b"2")]):
            self.assertRaises(ValueError, compat.unpack, zip_data(items))

    def test_windows_package(self):
        xml = b'''<Package xmlns="urn:fixture"><Identity Name="Studio" Publisher="test" Version="1.0.0.0"/>
          <Dependencies><PackageDependency Name="data"/></Dependencies>
          <Applications><Application Id="main" Executable="bin/test.exe"/></Applications>
          <Capabilities><Capability Name="internetClient"/></Capabilities></Package>'''
        data = zip_data([("AppxManifest.xml", xml), ("bin/test.exe", b"opaque bytes")])
        result = compat.inspect(data)
        self.assertEqual(result["format"], "AppX/MSIX")
        self.assertEqual(result["dependencies"][0]["Name"], "data")
        self.assertEqual(result["capabilities"], ["internetClient"])
        self.assertFalse(result["signature_checked"])
        self.assertRaises(ValueError, packages.manifest, b"<!DOCTYPE x><Package/>")

    def test_apple_bundle_and_dmg(self):
        for fmt in (plistlib.FMT_XML, plistlib.FMT_BINARY):
            info = plistlib.dumps({"CFBundleIdentifier": "io.example.app", "CFBundleExecutable": "App"}, fmt=fmt)
            data = zip_data([("App.app/Contents/Info.plist", info), ("App.app/Contents/MacOS/App", b"fixture")])
            self.assertEqual(compat.inspect(data)["applications"][0]["executable"], "App.app/Contents/MacOS/App")
            body = plistlib.dumps({"resource-fork": {"blkx": [{}, {}]}}, fmt=fmt)
            trailer = bytearray(512)
            struct.pack_into(">4sII", trailer, 0, b"koly", 4, 512)
            struct.pack_into(">QQ", trailer, 216, 0, len(body))
            self.assertEqual(compat.inspect(body+trailer)["block_maps"], 2)
            struct.pack_into(">Q", trailer, 224, len(body)+1)
            self.assertRaises(ValueError, compat.inspect, body+trailer)

    def test_mach_universal(self):
        cpu = 0x1000007
        path = b"/usr/lib/libexample.dylib\0"
        n = (24+len(path)+7) & ~7
        command = struct.pack("<6I", 12, n, 24, 0, 0, 0) + path.ljust(n-24, b"\0")
        thin = struct.pack("<8I", 0xfeedfacf, cpu, 3, 2, 1, n, 0, 0)+command
        fat = images.FAT32 + struct.pack(">6I", 1, cpu, 3, 32, len(thin), 4) + b"\0"*4 + thin
        self.assertEqual(compat.inspect(fat)["slices"][0]["image"]["needed"], [path[:-1].decode()])
        self.assertRaises(ValueError, compat.inspect, fat[:-1])
        self.assertRaises(ValueError, compat.inspect, fat[:8]+b"\0"*4+fat[12:])

    @unittest.skipUnless(shutil.which("readelf") and Path("/bin/true").is_file(), "Linux tools unavailable")
    def test_real_elf(self):
        f = Path("/bin/true")
        obj = compat.inspect(f.read_bytes())
        text = subprocess.check_output(["readelf", "-ld", f], text=True, env={"LC_ALL": "C", "PATH": "/usr/bin:/bin"})
        self.assertEqual(obj["needed"], re.findall(r"\(NEEDED\).*?\[(.*?)\]", text))
        if obj["loader"]:
            self.assertIn(obj["loader"], text)

    def test_available_windows_launchers(self):
        paths = list(Path(sys.base_prefix).glob("lib/python*/site-packages/pip/_vendor/distlib/*.exe"))
        if not paths:
            self.skipTest("no local Windows launcher fixtures")
        for path in paths:
            obj = compat.inspect(path.read_bytes())
            self.assertTrue(obj["imports"])
            if shutil.which("objdump"):
                dump = subprocess.run(["objdump", "-p", path], capture_output=True, text=True)
                if dump.returncode == 0:
                    libs = [m["library"] for m in obj["imports"]]
                    self.assertEqual(libs, re.findall(r"DLL Name: (\S+)", dump.stdout))
                    for member in obj["imports"]:
                        for symbol in member["symbols"]:
                            if not symbol.startswith("#"):
                                self.assertIn(symbol, dump.stdout)


if __name__ == "__main__":
    unittest.main()
