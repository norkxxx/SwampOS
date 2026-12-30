#!/usr/bin/env python3
"""Assemble dev.43.2 from checked-in media. Never infer a guest pass from an image check."""
from argparse import ArgumentParser
from hashlib import sha256
import json
from pathlib import Path
import os
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT=Path(__file__).resolve().parents[1]
NAME='SwampOS-0.20.0-dev.43.2'
IMAGE=NAME+'-Live.iso'
SUPPORT=NAME+'-Build.zip'
MEDIA=ROOT/'downloads/build43.2'
EXPECTED={
    IMAGE+'.zip':'ab837cff35ac1c90ad56d701c89977006b293a42c600155de00b4750d2ee3cbe',
    SUPPORT:'35fbdc8b71e18457d68a11238d374e618217eeabb63c417912dfd19bce042ef7',
    IMAGE:'112e12ab5c0b29b9f10728567f66820024f3960e67e715ef62a9e0226cf67809'
}
FILES={'kernel.elf','kernel.bin','SwampOS.img','vault.ext4','FARKUAD.EFI',
       'Farkuad-Live.iso.sha256','Farkuad-Live.iso.report'}

def check(ok,message):
    if not ok:
        raise ValueError(message)

def hashof(b):
    return sha256(b).hexdigest()

def sums(files):
    return ''.join(f'{hashof(files[k])}  {k}\n' for k in sorted(files)).encode()

def archive(path,files,modes):
    with ZipFile(path,'x',ZIP_DEFLATED,compresslevel=9) as out:
        for name in sorted(files):
            obj=ZipInfo('SwampOS/'+name,(2026,12,30,0,0,0))
            obj.create_system=3
            obj.external_attr=(0o100000|modes.get(name,0o644))<<16
            out.writestr(obj,files[name],ZIP_DEFLATED,compresslevel=9)
    with ZipFile(path) as out:
        check(out.testzip() is None,"archive CRC mismatch")

def read_pack(filename,expected):
    path=MEDIA/filename
    check(hashof(path.read_bytes())==EXPECTED[filename],filename)
    with ZipFile(path) as z:
        check(set(z.namelist())==expected and len(z.namelist())==len(expected),"invalid inventory")
        return {name:z.read(name) for name in expected}

def stage(work):
    build=work/'build'
    build.mkdir(parents=True,exist_ok=True)
    pack=read_pack(IMAGE+'.zip',{IMAGE,IMAGE+'.sha256'})
    image=pack[IMAGE]
    check(hashof(image)==EXPECTED[IMAGE] and pack[IMAGE+'.sha256']==sums({IMAGE:image}),"image mismatch")
    binary=read_pack(SUPPORT,FILES)
    binary['Farkuad-Live.iso']=image
    check(binary['Farkuad-Live.iso.sha256']==sums({'Farkuad-Live.iso':image}),"image receipt")
    for name,raw in binary.items():
        (build/name).write_bytes(raw)
    subprocess.run([sys.executable,ROOT/'tests/live_image.py'],cwd=work,check=True)
    subprocess.run(['sh',ROOT/'scripts/check-catalog-volume.sh',build/'vault.ext4'],cwd=ROOT,check=True)
    with TemporaryDirectory() as tmp:
        other=Path(tmp,'check.iso')
        subprocess.run([sys.executable,ROOT/'tools/mkiso.py',other,build/'FARKUAD.EFI'],cwd=ROOT,check=True)
        check(other.read_bytes()==image,"hybrid reconstruction mismatch")
    return binary

def evidence(directory):
    logs={}
    for name in ('farkuad-optical-fullhd-guest.log','serial.log'):
        data=(directory/name).read_bytes()
        for required in (b'BOOT_OK',b'Signature and hashes OK',b'Rolled back. Grants cleared.',
                         b'ABI Linux exit 0',b'ABI Win64 exit 0',b'ABI Darwin exit 0',
                         b'ABI Linux fault 14',b'ABI Linux execution limit',b'Count 1 5 31'):
            check(required in data,f'{name} missing {required!r}')
        check(data.count(b'Count 1 5 31')>=2 and b'KERNEL_TRAP' not in data,name)
        logs['build/evidence/'+name]=data
    check((directory/'iso.sha256').read_text().split()[0]==EXPECTED[IMAGE],"VirtualBox hash")
    for x in directory.iterdir():
        if x.name=='iso.sha256' or x.suffix=='.png':
            logs['build/evidence/'+x.name]=x.read_bytes()
    return logs

def package(out,proof):
    with TemporaryDirectory() as tmp:
        binary=stage(Path(tmp))
    status=json.loads((ROOT/'BUILD_STATUS.json').read_text())
    check(status['iso']['sha256']==EXPECTED[IMAGE] and status['iso']['bytes']==len(binary['Farkuad-Live.iso']),"stale status")
    files,modes={},{}
    raw=subprocess.check_output(['git','ls-files','-s','-z'],cwd=ROOT)
    for row in raw.rstrip(b'\0').split(b'\0'):
        info,name=row.decode().split('\t',1)
        if name.startswith(('build/','downloads/')):
            continue
        mode,blob,index=info.split()
        check(mode in ('100644','100755') and index=='0','unsupported Git entry')
        data=(ROOT/name).read_bytes()
        check(not (ROOT/name).is_symlink() and not os.path.isabs(name),'unsafe entry')
        files[name]=data
        modes[name]=int(mode,8)&0o777
    subprocess.run(['git','diff','--exit-code','--quiet','--', '.',':!build',':!downloads'],cwd=ROOT,check=True)
    out.mkdir(parents=True,exist_ok=True)
    files['TREE.txt']=''.join(f'{k}\n' for k in sorted(files)).encode()
    archive(out/(NAME+'-Source.zip'),files,modes)
    for key,data in binary.items():
        files['build/'+key]=data
    if proof:
        files.update(evidence(proof))
    files['TREE.txt']=''.join(f'{k}\n' for k in sorted(set(files)|{'SHA256SUMS'})).encode()
    files['SHA256SUMS']=sums(files)
    archive(out/(NAME+'-Full.zip'),files,modes)
    (out/IMAGE).write_bytes(binary['Farkuad-Live.iso'])
    (out/(IMAGE+'.zip')).write_bytes((MEDIA/(IMAGE+'.zip')).read_bytes())
    assets={p.name:p.read_bytes() for p in out.glob(NAME+'-*')}
    check(len(assets)==4,"extra release payload")
    (out/'SHA256SUMS.txt').write_bytes(sums(assets))
    print(sums(assets).decode(),end='')

if __name__=='__main__':
    args=ArgumentParser()
    action=args.add_mutually_exclusive_group(required=True)
    action.add_argument('--stage',type=Path,help='create build directory in an empty test workspace')
    action.add_argument('--out',type=Path,help='create a fresh distribution directory')
    args.add_argument('--evidence',type=Path)
    opts=args.parse_args()
    if opts.stage:
        if (opts.stage/'build').exists():
            args.error("use a new test workspace")
        stage(opts.stage.resolve())
    else:
        package(opts.out,opts.evidence)
