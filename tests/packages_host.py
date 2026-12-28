"""Exercise the kernel reader with real package tools and small format fixtures."""
import io
from pathlib import Path
import struct
import subprocess as sp
import tempfile
import tarfile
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

    (root/"app/usr/bin").mkdir(parents=True)
    (root/"app/usr/bin/demo").write_bytes(b"demo")
    run("dpkg-deb", "--root-owner-group", "-Zgzip", "--build", "app", "nested.deb")
    check((root/"nested.deb").read_bytes(), "DEB", "stage-ok")

    for mode in ("w", "w:gz"):
        b = io.BytesIO()
        with tarfile.open(fileobj=b, mode=mode, format=tarfile.USTAR_FORMAT) as archive:
            for name, value in ((".PKGINFO", b"pkgname = demo"), ("usr/bin/demo", b"demo")):
                member = tarfile.TarInfo(name)
                member.size = len(value)
                archive.addfile(member, io.BytesIO(value))
        check(b.getvalue(), "pkg.tar", "stage-ok")

    def archive_with(last, value=b"last", mode=zipfile.ZIP_STORED):
        b = io.BytesIO()
        with zipfile.ZipFile(b, "w", mode) as archive:
            archive.writestr("usr/bin/demo", b"demo")
            archive.writestr(last, value)
        return bytearray(b.getvalue())

    for compression in (zipfile.ZIP_DEFLATED, zipfile.ZIP_STORED):
        check(archive_with("usr/share/license", mode=compression), "ZIP", "stage-ok")
    check(archive_with("usr/share/license"), "ZIP", "stage-capacity")
    for temp in ("../escape", "/absolute", "usr/../outside", "./usr/bin/demo",
                 "usr", "usr/bin", "usr/bin/demo/item", "a" * 32, "usr//escape"):
        check(archive_with(temp), "ZIP", "stage-path")
    check(archive_with("oversized", b"B"*8193), "ZIP", "stage-large")
    link = zipfile.ZipInfo("usr/bin/link")
    link.create_system = 3
    link.external_attr = 0o120777 << 16
    check(archive_with(link, b"demo"), "ZIP", "stage-kind")
    late = archive_with("usr/lib/test", b"payload-after-first")
    late[late.index(b"payload-after-first")] ^= 1
    check(late, "ZIP", "stage-crc")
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

    # The guest inspector exposes individual regular streams, never executes MSI actions.
    from foreign_packages_host import cfb
    fixture = bytearray(cfb(b"test"))
    fixture[1024+80:1024+96] = bytes.fromhex("84100c0000000000c000000000000046")
    struct.pack_into("<Q", fixture, 1024+120, 192)
    for i, name in enumerate(("䡀㼿䕷䑬㹪䒲䠯", "䡀㼿䕷䑬㭪䗤䠤", "䡀㽿䅤䈯䠶")):
        pos = 1024 + (i+1)*128
        label = (name+"\0").encode("utf-16le")
        fixture[pos:pos+len(label)] = label
        struct.pack_into("<HBB3I",fixture,pos+64,len(label),2,1,0xffffffff,
                         (i+2 if i<2 else 0xffffffff),0xffffffff)
        struct.pack_into("<IQ",fixture,pos+116,i,4)
        struct.pack_into("<I",fixture,1536+4*i,0xfffffffe)
    check(fixture, "MSI", "test")
    struct.pack_into("<I",fixture,1536+4,0)
    check(fixture, "reject")

    fat = struct.pack(">7I",0xcafebabe,1,0x100000c,0,32,len(mach+segment)+4,4)+bytes(4)
    check(fat+mach+segment+b"test", "Universal")
    check(fat+mach+segment+b"te", "reject")
    check(fat+bytes(108), "reject")
