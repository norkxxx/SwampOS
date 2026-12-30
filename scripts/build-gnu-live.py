#!/usr/bin/env python3
"""Local GNU x86-64 cross-check. Normal make live continues to use Clang and libext2fs."""
from hashlib import sha256
from pathlib import Path
import os
import shutil
import subprocess
import sys

root=Path(__file__).resolve().parents[1]
os.chdir(root)
sys.path.insert(0,str(root/'tools'))
from live_volume import APPS,volume

def run(*cmd,cwd=root,**kw):
    return subprocess.run(cmd,cwd=cwd,check=True,**kw)

base=root/'build'
work=base/'gnu-live'
out=work/'build'
out.mkdir(exist_ok=True,parents=True)
run('make','-j4','build/SwampOS.img',*['build/'+name+'.elf' for name in APPS])
run(sys.executable,'-B','tools/live_catalog.py')
for file in ('kernel.elf','kernel.bin','SwampOS.img'):
    shutil.copyfile(base/file,out/file)
(out/'vault.ext4').write_bytes(volume(base))
run('sh','scripts/check-catalog-volume.sh',out/'vault.ext4')
# Keep the address comparison in kernellab RIP-relative when linking ELF objects as PE.
(work/'hidden.h').write_text('extern void lab_jump(void) __attribute__((ms_abi,noreturn,visibility("hidden")));\n')
objects=[]
for name in ('kernellab','handoff','pci_resource'):
    obj=work/(name+'.o')
    run('gcc','-include',work/'hidden.h','-DFARKUAD_LIVE=1','-Os','-m64','-mno-red-zone',
        '-fshort-wchar','-ffreestanding','-fno-stack-protector','-fno-asynchronous-unwind-tables',
        '-fno-unwind-tables','-fpie','-fno-ident','-fno-jump-tables','-fno-merge-constants',
        '-fvisibility=hidden','-c','boot/uefi/'+name+'.c','-o',obj)
    reloc=run('readelf','-rW',obj,capture_output=True).stdout
    if b'GOT' in reloc:
        raise RuntimeError("unsupported ELF GOT relocation in UEFI front end")
    objects.append(obj)
jump=run('gcc','-E','boot/uefi/live_jump.S',capture_output=True,text=True).stdout
(work/'jump.S').write_text(jump.replace('.section .rdata,"dr"','.section .rodata,"a"'))
run('as','--64','jump.S','-o','jump.o',cwd=work)
efi=out/'FARKUAD.EFI'
run('ld','-mi386pep','-s','--no-insert-timestamp','--enable-reloc-section','--subsystem','10',
    '--image-base=0x10000000','-e','efi_main',*objects,work/'jump.o','-o',efi)
iso=out/'Farkuad-Live.iso'
run(sys.executable,'tools/mkiso.py',iso,efi)
run(sys.executable,root/'tests/live_image.py',cwd=work)
run(sys.executable,'tools/image_report.py',iso,efi,out/'kernel.bin',out/'kernel.elf',
    out/'vault.ext4','--output',str(iso)+'.report')
digest=sha256(iso.read_bytes()).hexdigest()
Path(str(iso)+'.sha256').write_text(digest+'  '+iso.name+'\n')
print(iso,digest)
