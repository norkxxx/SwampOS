"""Exercise the kernel reader with real package tools and small format fixtures."""
import io
from pathlib import Path
import struct
import subprocess as sp
import tempfile
import zipfile
import zlib

binary = Path("build/packages_host").resolve()
with tempfile.TemporaryDirectory() as td:
    root = Path(td)
    def run(*cmd, **kw):
        sp.run(cmd, check=True, cwd=root, **kw)

    def check(data, kind, *args):
        (root/"sample").write_bytes(data)
        run(binary, "sample", kind, *args)

    run("as", "--64", "-o", "test.o", input=b".text\n.globl _start\n_start: ret\n")
    run("ld", "-m", "i386pep", "-e", "_start", "test.o", "-o", "test.exe")
    run("ld", "test.o", "-o", "test.elf")
    check((root/"test.exe").read_bytes(), "PE32+")
    check((root/"test.elf").read_bytes(), "ELF64")
    check(b"MZ"+b"\0"*63, "reject")

    (root/"app/DEBIAN").mkdir(parents=True)
    (root/"app/DEBIAN/control").write_text(
        "Package: swamp-test\nVersion: 1.0\nArchitecture: all\n"
        "Maintainer: Test <test@example.invalid>\nDescription: Read only\n")
    text = "SwampOS package test.\n"
    (root/"app/readme").write_text(text)
    for compressor in ["none", "gzip"]:
        run("dpkg-deb", "--root-owner-group", "-Z"+compressor, "--build", "app", "test.deb")
        deb = (root/"test.deb").read_bytes()
        check(deb, "DEB", text)
        check(deb[:-7], "reject")
    for mode in [zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED]:
        b = io.BytesIO()
        with zipfile.ZipFile(b, "w", mode) as archive:
            archive.writestr("../never-as-a-path", text)
            archive.writestr("App.app/Contents/MacOS/file", b"xyz")
        data = bytearray(b.getvalue())
        check(data, "ZIP", text)
        data[30+len("../never-as-a-path")+1] ^= 0x20
        check(data, "ZIP", "crc")
    assert not (root.parent/"never-as-a-path").exists()
    toc = b"<xar><toc><file><name>Payload</name></file></toc></xar>"
    compressed = zlib.compress(toc)
    check(struct.pack(">4sHHQQI", b"xar!",28,1,len(compressed),len(toc),0)+compressed, "XAR", toc)
    check(b"xar!"+bytes(30), "reject")
    mach = struct.pack("<8I",0xfeedfacf,0x100000c,0,2,1,72,0,0)
    segment = struct.pack("<II16sQQQQIIII",0x19,72,b"__TEXT",0,4,104,4,5,5,0,0)
    check(mach+segment+b"test","Mach-O 64","test")
    check(mach+segment+b"tes","reject")
    udif = bytearray(512)
    struct.pack_into(">4sII",udif,0,b"koly",4,512)
    struct.pack_into(">QQ",udif,216,0,8)
    check(b"<plist/>"+udif,"UDIF","<plist/>")
    cfb = bytearray(1024)
    cfb[:8] = bytes.fromhex("d0cf11e0a1b11ae1")
    struct.pack_into("<HH",cfb,28,0xfffe,9)
    cfb[512+66] = 5
    check(cfb,"CFB")
