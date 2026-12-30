"""Rebuild the self-contained amd64 package with the real Debian packager."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
from shutil import copyfile
import os

def build():
    with TemporaryDirectory() as tmp:
        root=Path(tmp)/'package'
        program=root/'usr/bin/count'
        program.parent.mkdir(parents=True)
        (root/'DEBIAN').mkdir()
        copyfile('applications/examples/control',root/'DEBIAN/control')
        run(['gcc','-Os','-nostdlib','-static','-s','-mgeneral-regs-only','-mno-red-zone',
             '-fno-asynchronous-unwind-tables','-fno-stack-protector','-fcf-protection=none',
             '-fno-pie','-no-pie','-Wl,-z,noseparate-code,--build-id=none',
             'applications/examples/count.c','-o',program],check=True)
        assert program.stat().st_size<=8192
        result=run([program],input=b'one two\nthree\n',capture_output=True,check=True)
        assert result.stdout==b'Count 2 3 14\n'
        run(['dpkg-deb','--root-owner-group','-Zgzip','--build',root,'applications/catalog/count.deb'],
            check=True,env=dict(os.environ,SOURCE_DATE_EPOCH='1690000000'))
        copyfile(program,'applications/catalog/count.elf')

if __name__=='__main__':
    build()
