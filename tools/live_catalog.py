#!/usr/bin/env python3
"""Rebuild the optional offline Live catalog. Ordinary OS builds do not sign."""
import argparse
from pathlib import Path
from struct import pack
from subprocess import run
import swp

catalog = Path("applications/catalog")
src = Path("applications/examples")
out = Path("build")
names = ("base.swp","hello.swp","hello2.swp","linux.swp","win.swp","mac.swp","count.swp")

def trust(key):
    raw = key.public_bytes(swp.serialization.Encoding.Raw,swp.serialization.PublicFormat.Raw)
    return "#pragma once\nstatic const unsigned char live_trust[32]={"+",".join("0x%02x"%b for b in raw)+"};\n"

def asm(name):
    obj = out/(name+".o64")
    run(["as","--64",src/(name+".S"),"-o",obj],check=True)
    return obj

def examples():
    for name in ("linux","fault","spin"):
        run(["ld","-m","elf_x86_64","-z","noexecstack","-static","-s","-o",catalog/(name+".elf"),asm(name)],check=True)
    # GNU ld generates the import library from .def. No DLL is shipped or loaded.
    run(["ld","-mi386pep","--dll","--no-insert-timestamp","-s","-e","0",
         "--defsym=ReadFile=0","--defsym=GetStdHandle=0","--defsym=WriteFile=0","--defsym=ExitProcess=0",
         "-o",out/"defs.dll","--out-implib",out/"kernel32.lib",src/"windows.def"],check=True)
    run(["ld","-mi386pep","--no-insert-timestamp","-s","--subsystem","console",
         "-e","start","-o",catalog/"win.exe",asm("windows"),out/"kernel32.lib"],check=True)
    # SDK-free static MH_EXECUTE with one RX segment and LC_UNIXTHREAD.
    run(["objcopy","-O","binary","-j",".text",asm("darwin"),out/"darwin.text"],check=True)
    code = (out/"darwin.text").read_bytes()
    base = 0x100000000
    def segment(name,va,length,size,protection):
        return pack("<II16sQQQQIIII",25,72,name,va,length,0,size,protection,protection,0,0)
    commands = (segment(b"__PAGEZERO",0,base,0,0)+segment(b"__TEXT",base,4096,4096,5)
                +pack("<IIII21Q",5,184,4,42,*([0]*16),base+512,0,0,0,0))
    hdr = pack("<8I",0xfeedfacf,0x1000007,3,2,3,len(commands),1,0)
    (catalog/"mac.macho").write_bytes(((hdr+commands).ljust(512,b"\0")+code).ljust(4096,b"\0"))

def sign(key):
    from build_count import build
    build()
    examples()
    catalog.joinpath("trust.h").write_text(trust(key.public_key()))
    catalog.joinpath("catalog.pub").write_bytes(key.public_key().public_bytes(
        swp.serialization.Encoding.PEM,swp.serialization.PublicFormat.SubjectPublicKeyInfo))
    def save(file,name,version,files,app=True):
        data = swp.build(name,version,files,key,{"base":"1.0.0"} if app else {},
                         ["console"] if app else [])
        (catalog/file).write_bytes(data)
    save("base.swp","base","1.0.0",{"share/readme.txt":b"SwampOS signed Live catalog v1\n"},False)
    save("hello.swp","hello","1.0.0",{"bin/hello":(out/"hello.elf").read_bytes()})
    save("hello2.swp","hello","1.1.0",{"bin/hello":(out/"sdk-demo.elf").read_bytes()})
    for name,file in (("linux","linux.elf"),("win","win.exe"),("mac","mac.macho"),("count","count.elf")):
        save(name+".swp",name,"1.0.0",{"bin/"+name:(catalog/file).read_bytes()})

def verify():
    import zipfile
    key=swp.public(catalog/"catalog.pub")
    swp.require((catalog/"trust.h").read_text()==trust(key),"catalog key and kernel disagree")
    for name in names:
        data=(catalog/name).read_bytes()
        swp.require(len(data)<=65536,"catalog too big")
        manifest=swp.verify(data,key)
        other={"win":"win.exe","mac":"mac.macho","linux":"linux.elf","count":"count.elf"}.get(manifest["name"])
        if other:
            with zipfile.ZipFile(catalog/name) as z:
                swp.require(z.read("payload/bin/"+manifest["name"])==(catalog/other).read_bytes(),"binary differs")
    print("PASS: Live catalog signature, payload digests, public key and standalone programs")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    g=p.add_mutually_exclusive_group()
    g.add_argument("--sign",metavar="ENCRYPTED_PEM")
    g.add_argument("--new-demo-key",action="store_true",help="replace trust and sign once, discarding secret")
    args=p.parse_args()
    if args.sign or args.new_demo_key:
        sign(swp.private(args.sign) if args.sign else swp.Ed25519PrivateKey.generate())
    verify()
